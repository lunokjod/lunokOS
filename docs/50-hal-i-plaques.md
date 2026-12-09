# 50 · HAL i plaques

### La càmera, el servidor web i l'mDNS (1.1.0, docs/47)

Tres interfícies noves al HAL, totes amb la regla de sempre —**una placa que no la té contesta `nullptr` i la capacitat no
s'encén**—:

- **`ICamera`** (`hal/camera.h`): un sensor que dona **un fotograma cedit i no copiat** (`camera_frame` + `camera_release`), els
  seus comandaments per nom (`CameraKnob`, la taula única de docs/47) i el `camera_sleep` que l'apaga per no buidar la cel·la. La
  cablada dels setze pins és de la placa (`CameraWiring`, `esp32_camera_with`), i el driver és el component oficial
  `espressif/esp32-camera` (docs/80).
- **`IWebServer`** (`hal/web.h`): el servei, amb el **porter** del nucli (`web_set_handler`) cridat a la tasca del servidor, i el
  **pompat** (`web_park`/`web_take`/`web_answer`) per a les rutes que contesta el torn de l'app. A la placa és `esp_https_server`
  amb `CONFIG_ESP_HTTPS_SERVER_ENABLE`; a l'emulador, un socket del host (docs/85).
- **`IMdns`** (`hal/mdns.h`): el nom d'aquesta placa a la xarxa local, un servei amb el seu TXT (quatre parells com a molt) i la
  pregunta de qui hi ha. A la placa és el component `espressif/mdns`; a l'emulador, un registre.

I dues portes més a `INet`: **`wifi_ip`/`wifi_rssi`**, que és on és la placa i amb quin senyal (el que una càmera publica quan
l'mDNS no arriba). **El punt d'accés no hi és encara** —amo: *«farem l'ap també.... pero no ara»*—: serà `ap_start/ap_stop/ap_ip/
ap_clients` i el mode `WIFI_MODE_APSTA` que la provisió ja fa servir.

**El nom de la placa** surt d'un sol lloc: `hal::the_board_name()` (els dos darrers bytes de l'eFuse del Bluetooth) i el que fa
que `sys.name()`, l'mDNS i el teclat de Bluetooth diguin tots el mateix. El HAL d'ESP32 el instal·la a `esp32_caps()`, que és per
on passa tota banda del xip.

## Dues capes de sota, no una

- **HAL** (*Hardware Abstraction Layer*): els **dispositius**. Rellotge, discs, xarxa, energia, llum,
  botó, sensor. Cada placa implementa els que té.
- **PAL** (*Platform Abstraction Layer*): el **sistema de sota**. Cua d'esdeveniments, consola,
  rellotge monòton, reinici. Cada sistema operatiu (FreeRTOS o POSIX) n'implementa una.

Si una cosa és «un aparell que es pot endollar», és HAL. Si és «una manera de fer cues», és PAL.

## Interfícies del HAL

Totes són classes amb funcions virtuals pures, sense memòria dinàmica i sense excepcions. Una placa
que no té un dispositiu torna `nullptr` i la seva capacitat és `false`.

| Interfície | Què abstrau | Lite | Matrix | Paper | T-Koala | Emulador |
|---|---|---|---|---|---|---|
| `IClock` | hora de paret, rellotge monòton, **un sol** despertador, i tornar a prendre l'hora al xip | ✓ | ✓ | ✓ (**amb la BM8563**: l'hora sobreviu al cable, el xip arma el despert i corregeix el comptador després de cada son) | ✓ | ✓ |
| `IStorage` | un volum muntat: stat, list, open, read, write, seek, close, remove, mkdir, rename, space, **`flush`** (0.189.18: el que el backend tingui a mig fer; a l'emulador és un `sync()` del PC i a l'ESP32 no n'hi ha cap d'enllaçable, perquè cada fitxer es tanca dins la crida que l'escriu) | ✓ | ✓ | ✓ | ✓ (LittleFS i targeta) | ✓ |
| `IKeyValue` | claus i valors, exposats com a fitxers a `/nvs`, i **`commit`** (0.189.18: la baixada el demana abans de tallar el corrent, i el backend de la placa ja el fa a cada `set`) | ✓ | ✓ | ✓ | ✓ | ✓ |
| `INet` | la ràdio: connectar, escanejar, provisioning, NTP i una pàgina | ✓ | ✓ | ✓ (provat a la placa) | ✓ (el mateix codi; pendent de provar a la placa) | **la ràdio és de mentida i la pàgina no**: `curl` la baixa de debò (docs/85) |
| `IPower` | bateria, son (**només a les plaques que en fan**: `board::sleeps()` és fals als dos ATOM des de la 0.200.75), **apagar** (tallar el corrent de debò), velocitat del processador, i si el son profund és una **apagada**; **`can_power_off()`** (0.189.18) diu si la placa té el corrent a la mà **sense intentar-ho**, perquè la baixada no gasti el repòs d'una targeta en una placa que no es pot apagar; **`can_sleep_on_idle()`** (0.190.272) és una altra pregunta —si la política d'oci pot posar-la a dormir— perquè «el son és una apagada» i «el son estalvia la placa» no són el mateix, i confondre-les deixava la T5 sense `Sleep after` | **velocitat i prou** des de la 0.200.75 (**no dorm**: ni light ni deep, `board::sleeps()` és fals); **no es pot apagar**, no té el seu corrent; `on_a_cable()` diu si el carregador veu una entrada bona (el `VBUS_STAT` del `BQ25896`, 1.0.3) | ✓ (el mateix) | ✓ (bateria i son; el son profund apaga; `power_off` fa **la seqüència del fabricant**: desarma el xip del rellotge, espera 600 ms, baixa la **GPIO23** (panell), la **GPIO5** (ports), la **GPIO2** (corrent principal) i posa el xip a dormir profund, o sigui que només el botó la torna a encendre) | ✓ (la bateria pel **BQ27220** i el cable pel **BQ25896**; el son profund és un son de l'ESP32 i **no** una apagada, però `can_sleep_on_idle` diu que sí; `power_off` talla el **`BATFET`** del carregador i **no pot amb el cable a dins**, que és la regla del fabricant; la baixada posa la llum a zero, baixa els rails del panell i subjecta els resets del tàctil i del LoRa, com el seu `ui_sleep()`) | ✓ (son i velocitat; **no hi ha indicador de bateria** i no es pot apagar) — el Koala **sí que dorm** (0.200.75) | de mentida (el model del Paper acaba el procés; **els dos models d'ATOM no dormen**, `Model::sleeps`) |
| `ILed` | un llum o una tira: quants n'hi ha, el sostre del canal, pintar | 1 | 25 | — (no en té) | 1 (LED verd a GPIO5, només encès/apagat) | el del model: 1, 25, 0 o 1 |
| `IInput` | les tecles: quantes n'hi ha, si una és premuda i quant fa | ✓ (1) | ✓ (1) | ✓ (3) | — (cap tecla; el botó és RST) | ✓ (les del model) |
| `IImu` | acceleració, gir i temperatura del xip inercial | — | ✓ | — | — | de mentida |
| `IA2dp` | **la ràdio que envia so** (0.200.75): buscar els altaveus del Classic, lligar-s'hi i compondre el to que sona —mai rebre'n, que seria el costat *sink* i aquest build no el porta— | ✓ (**només la banda de Bluedroid**, `m5-atom-lite-bluedroid-idf`; la resta de bandes tornen `nullptr` i la taula `a2dp` de Lua no hi és) | — | — | — | — |
| `ISensor` | l'aire: temperatura i humitat relatives | — | — | ✓ (**SHT30**, a la I2C interna; es mesura quan es demana i no té estat) | — | de mentida (el model del Paper) |
| `ISurface` (sobre un `IDisplay` buit) | la pantalla: la mida, els modes de pintat i l'espera de la tinta | — | — | ✓ (e-ink **IT8951E**, amb `init`, `du`, `gc16`, `gl16`, `glr16`, `gld16`, `du4` i `a2` i la línia `engine flag` del log) | — | ✓ (el vidre del model, amb `--display` i la finestra amb `--gui`, docs/85) |

El contracte sencer, amb totes les funcions i els comentaris que les expliquen, és a
`lib/hal/include/hal/hal.h`. **Quan aquest document i el capçalari no diguin el mateix, mana el
capçalari**: aquí hi ha el perquè de les decisions, no una còpia de les signatures.

```cpp
class IPlatform {
 public:
  virtual const char* id() const = 0;      // "m5stack-atom", "m5stack-atom-matrix"; a l'emulador, el model
  virtual const char* family() const = 0;  // "esp32": el que un manifest vol dir amb "esp32"
  virtual bool emulator() const = 0;       // cert només al PC
  // Les plaques a les quals aquesta banda respon: el seu `id()` i prou, també a l'emulador,
  // que respon el model que se li ha dit que sigui. És contra això i la família que es
  // compara `boards` (docs/40).
  virtual uint32_t board_count() const { return 1; }
  virtual const char* board_name(uint32_t index) const {
    return (index == 0) ? id() : nullptr;
  }
  // **L'alimentació de la placa, agafada abans de qualsevol altra cosa** (0.189.24): una placa que s'aguanta el corrent
  // amb un pin rep aquesta crida a la primera línia de l'arrencada; la que no, no fa res (docs/50 § «Apagar tot el que es
  // pot apagar»). És idempotent i no pot fallar.
  virtual void hold_the_power() {}
  virtual const Caps& caps() const = 0;
  virtual uint32_t heap_limit_kb() const = 0;
  virtual IClock* clock() = 0;
  virtual IStorage* storage(const char* mount) = 0;   // "/littlefs", i "/sd" on hi hagi ranura
  virtual IKeyValue* nvs() = 0;
  virtual INet* net() = 0;
  virtual IPower* power() = 0;
  virtual ISurface* display() = 0;   // nullptr a les plaques sense vidre (els ATOM i el T-Koala)
  virtual ILed* led() = 0;
  virtual IInput* input() = 0;
  virtual IImu* imu() = 0;
  // **La ràdio que envia so** (0.200.75): no és una funció pura perquè gairebé cap placa no la té, i una banda que no la
  // porta no ha d'escriure res —la mateixa regla del LoRa i el GPS, amb un `nullptr` com a resposta per omissió— (docs/30, docs/50).
  virtual IA2dp* a2dp() { return nullptr; }
};
```

Tres decisions que valen per a totes les interfícies:

- **Ningú no espera el maquinari.** La ràdio, l'escaneig, el provisioning, el NTP i una baixada de
  més comencen i **tornen de seguida**; el nucli pregunta com va a cada torn. Una crida que es queda
  esperant un xip és un prompt que no respon (docs/30, docs/60).
- **Ningú no reserva memòria.** Els buffers són fixos i de mida coneguda; quan no n'hi ha, l'error es
  torna com a valor i es diu. El pressupost és a docs/75.
- **Un sol despertador.** `arm_wake` arma el pròxim termini i prou: dos despertadors volen dir que un
  d'ells no es complirà (docs/60).

## El que és del xip i no de la placa

Una placa no és només un xip, però tot el que és del xip és el mateix a totes les plaques d'aquest
projecte, i escriure-ho dues vegades és escriure-ho dues vegades. Viu a **`lib/hal_esp32/`**, i una
llibreria de placa no en copia res: ho fa servir i diu els pins.

| A `lib/hal_esp32/` | Per què és del xip |
|---|---|
| `esp32/caps.h` | Les capacitats que el xip té a qualsevol placa: consola, ANSI, rellotge del SoC i el seu despert, NVS, els dos sons i la ràdio amb provisioning i pàgina. Una placa **les hereta i només afegeix** el que té de seu |
| `esp32/storage.h` | LittleFS sobre la partició de dades, trobada per la seva etiqueta |
| `esp32/nvs.h` | El magatzem clau-valor sobre la partició `nvs` |
| `esp32/clock.h` | El rellotge del SoC i l'època a la memòria RTC, que sobreviu al son profund |
| `esp32/power.h` | Els dos sons, el temporitzador del RTC i les tres freqüències del processador. Rep quin pin desperta el xip, o cap |
| `esp32/gpio_keys.h` | El **lector** de tecles en un GPIO: actiu en baix, sense interrupció, 10 ms de rebot. **El xip no té cap tecla**: quines n'hi ha, en quin pin i en quina cara ho diu la taula de la placa |
| `esp32/ws2812.h` | El **controlador** d'una tira de WS2812 per RMT. **El xip no té cap llum**: el pin i quantes n'hi ha són paràmetres de plantilla que posa la placa (els buffers són de la mida de la tira d'aquella placa, docs/75) |
| `esp32/net.h` | La ràdio: `esp_wifi` directe, scans, provisioning (AP i Bluetooth), NTP i una pàgina amb TLS |
| `esp32/sd_card.h` | Una targeta al **slot** de la placa: FATFS per SPI i les crides de fitxer. **El xip no té ranura**; els quatre pins i l'host SPI els diu la placa. La targeta i el panell del Paper comparteixen bus |
| `esp32/i2c.h` | El bus I2C: una parella de pins i les dues transaccions que parlen tots aquests xips (escriure, i escriure un registre i llegir-ne). **El xip no té cap xip penjat**; què hi ha a la línia ho diu cada placa |
| `esp32/bm8563.h` | El **rellotge amb pila** d'aquesta família de xips: hora en BCD, el bit VL que diu si ha perdut la pila, i l'escriptura. La placa diu l'adreça i el bus |
| `esp32/rtc_clock.h` | El patró de qualsevol placa amb un rellotge amb pila a sobre del del xip: el SoC compta (monòton i despert) i el xip recorda (es llegeix a l'arrencada i s'hi escriu a cada `set_epoch`) |

La línia que separa les dues llibreries és aquesta: **si el codi no sap sobre quina placa corre, és
del xip; si ha de saber un pin, una etiqueta de partició o quants llums hi ha, és de la placa.** I el
que el xip **no** té és cap tecla i cap llum: el que hi ha a `hal_esp32` són els **lectors i els
controladors** del que una placa hi enganxa, no els aparells. Per això `esp32_caps()` no diu `input`
ni `led`, i els diu cada placa que de debò els té.

## La identitat de la placa

La identitat no és dins de cap HAL: és una llibreria pròpia per placa, a `lib/board_<id>/include/board/`,
amb dues capçaleres de nom fix:

| `board/identity.h` | Què diu |
|---|---|
| `id()` | el nom de la placa: `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `esp32dev`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` i `m5-timer-camera-f`; a l'emulador, el model que se li ha dit que és |
| `family()` | el xip: `esp32`, i val per a les set plaques. **No és cap nom de `boards`** des de la 1.0.5: un manifest diu la placa pel seu nom (docs/40) |
| `emulator()` | cert només al PC, i és el que diu que la placa de sota `id()` és de mentida |
| `led_count()` | quants llums: 1 al Lite, 25 al Matrix, cap al Paper, 1 al T-Koala, 1 a la T5S3 (la del carregador) i 1 a la TimerCamera. **A l'ESP32 de DevKit és 1 i no hi ha cap llum a la placa**: el marc del driver és una plantilla sobre aquest número i zero no és un marc, o sigui que `led.play` escriu en un pin sense res al darrere. **A l'emulador no hi és**: el nombre de llums el diu el model (`emu::model().lights`: 1 al Lite, al T-Koala, a la T5S3 i a la TimerCamera, 25 al Matrix i 0 al Paper) |
| `led_max()` | el sostre d'un canal: 255 al Lite, al T-Koala, a la T5S3, a la TimerCamera i al DevKit (i 0 al Paper, que no en té cap); **20 al Matrix**, que és el número de M5Stack perquè més brillantor escalfa l'acrílic |
| `has_imu()` | si la placa porta sensor inercial |
| **`LUNOK_GLASS`** | **si aquest build porta vidre**, i és un `#define` i no una funció: 1 al Paper, a la T5S3 i a l'emulador; 0 als dos ATOM, a l'ESP32 de DevKit, al T-Koala i a la TimerCamera |

L'emulador té una cosa que cap placa no té: **`models_count()`, `model(i)` i `default_model()`**, els sis models
que sap ser —`m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` i
`m5-timer-camera-f`—. No els respon tots alhora:
la persona li diu quin és (`--board m5stack-paper`, i **cal dir-lo**: l'emulador no tria placa) i `id()` i
`board_name()` responen **aquell**, de manera que una app s'accepta o es refusa al PC igual que a la
placa (docs/40, docs/85). `sys.emulator` continua cert: el nom és el d'una placa que existeix i el
maquinari de sota és fals.

El maquinari fals **segueix el model** que l'emulador ha rebut —capacitats, nombre de llums, nombre de
tecles, sensor, indicador de bateria, ranura i FRAM surten tots de `emu::model()`—, perquè una app que
demani més del que té la seva placa no ho trobi a l'emulador i es cregui un número de mentida. L'únic que
encara és comú als quatre models és la **forma de les tecles** (el dial compost de la Paper: cara
esquerra, `centre`/`up`/`down`), i això és el que queda a M8 (docs/90).

`board/impl.h` arrossega les capçaleres de debò (el HAL d'aquesta placa i la seva PAL), i només
l'inclou `src/board_link.cpp`.

### `LUNOK_GLASS`: el vidre i el que penja d'ell (0.179.9)

**Un `#define` i no una funció, perquè la pregunta es fa abans del compilador.** `LUNOK_GLASS` és l'única cosa de la
identitat que no pot ser una funció: el que decideix és **quines unitats de traducció existeixen**, i una funció no pot
treure un fitxer d'un build. La pregunta de debò —si la placa que corre té pantalla— continua sent la del HAL
(`kCapDisplay`, i `sys.caps` la contesta), i `hal/hal.h` inclou `board/identity.h` i peta amb un `#error` si una identitat
no diu quin dels dos valors és, perquè una placa nova que s'oblidi no es compili en silenci com un sistema sense pàgina.

| Què | Amb `LUNOK_GLASS 1` | Amb `LUNOK_GLASS 0` |
|---|---|---|
| `kernel/ui.cpp`, `font.cpp`, `book.cpp`, `splash.cpp`, `display.cpp`, `bar.cpp`, `touch.cpp`, `orientation.cpp` | tot el fitxer | el fitxer és buit |
| les llibreries `epub`, `zip`, `inflate`, `ttf` i `img` | al build | **no s'enllaça ni un byte** (`qr` sí: un QR s'imprimeix en text) |
| el pont de Lua | totes les taules | **les mateixes taules, i contesten** (0.190.183): `ui.label(...)` torna `nil, {code = "E_UNSUPPORTED", message = "this board has no display"}` en lloc de no existir, perquè una API que desapareix diu una mentida sobre el sistema (l'amo: *«L'API hauría ser igual per tots, si no quina gracia té?»*) |
| els comandaments de la consola | tots | tots, i els de la pàgina contesten el que és veritat: `splash` diu `no glass on this board` i `cfg keyboard` diu que aquest build no en porta cap; `lua`, `run`, `apps`, `mem`, `net` i la resta no canvien |

**I el que el sistema encara crida d'una pàgina que no hi és, contesta des d'un sol fitxer** (`kernel/src/no_glass.cpp`):
un `attach()` que no fa res, una barra que no diu res, un dit que no hi és. És el que fa que el shell i el nucli no hagin de
preguntar de quina placa són a cada línia: el camí sense vidre és el mateix codi amb les respostes curtes.

**I cada porta nova del shell hi ha de tenir la seva resposta, o les cinc plaques no enllacen** (0.189.141): `display.cpp`
és tot dins `#if LUNOK_GLASS`, o sigui que una crida que `shell.cpp` fa a `display::` —`surface()`, la que diu si hi ha un vidre
on tornar amb la casa del panell— existeix al codi i **no té definició** en aquest build: compila i no enllaça, i el que es veu
és `undefined reference to 'kernel::display::surface()'` en un `pio run` de l'Atom. Les sis construccions són el que ho vigila
(docs/75, docs/80).

**El preu, mesurat** (11/11, `pio run` de les cinc plaques, `firmware.bin`): l'ATOM Lite i l'ESP32 de DevKit passen de
**2 302 464 B a 2 105 456 B** (−197 008 B, un 8,6 %), el Matrix de 2 302 576 a 2 105 536 i el T-Koala de 2 378 240 a
2 172 960 (−205 280). La ranura de 2 621 440 B passa de **319 KB lliures a 516 KB**: la meitat del que ocupava la pàgina
que aquestes quatre plaques no poden ensenyar (docs/75). **I des de la 0.190.183 el pont de Lua no s'hi estalvia**: 79 KB de codi i
840 B de RAM a l'ATOM tornen al build perquè les taules hi siguin i contestin, o sigui que l'estalvi de debò és la pàgina i no la seva API
(docs/30).

**I es pot veure al PC**: la identitat de l'emulador és `#ifndef LUNOK_GLASS / #define … 1`, o sigui que
`PLATFORMIO_BUILD_FLAGS=-DLUNOK_GLASS=0 pio run -e emulator` fa un emulador sense pàgina —el mateix nucli, el mateix
shell, el mateix intèrpret— i és la manera de veure què arrenca una placa sense vidre sense gravar un xip (docs/80, docs/85).

**Com es tria una placa, sense cap `#ifdef`.** Cada entorn de `platformio.ini` afegeix
`-Ilib/board_<id>/include` i fa `lib_ignore` de les altres identitats, o sigui que cada build en veu
**exactament una**. Dues precaucions que aquest mecanisme imposa:

- **Les identitats han de ser dins de `lib/`.** El cercador de dependències de PlatformIO només segueix
  capçaleres que siguin d'una llibreria: amb `board/impl.h` en un directori del projecte, el cercador
  no veia `hal_atom` i el build petava amb `hal_atom.h: No such file or directory`. Ara falla **fort**,
  que és el que es vol.
- **`lib_ignore` ha de ser complet.** PlatformIO posa els `-I` de les llibreries **davant** dels del
  `build_flags` (`piolib.py`: `PrependUnique(CPPPATH=…)` contra l'`Append` dels flags), o sigui que
  dues capçaleres `board/identity.h` al camí es decidirien per ordre i en silenci. Amb `lib_ignore` no
  n'hi ha dues.

**El Matrix no és una placa de PlatformIO**: les dues entorns escriuen `board = m5stack-atom` perquè el
xip, la flash i la taula de particions són els mateixos, i aquest nom no les pot distingir. Per això la
identitat del Matrix diu `m5stack-atom-matrix`, i una app que hagi de triar camí de maquinari té un nom
per fer-ho (docs/40).

**El T-Koala és una placa de PlatformIO pròpia**, `boards/ttgo-t-koala.json`, perquè el WROVER-B no és
cap dels mòduls que la plataforma porta amb PSRAM: el fitxer diu la flash QIO de 40 MHz, la PSRAM QSPI,
`BOARD_HAS_PSRAM` i el remei de la cache del xip. La identitat és `ttgo-t-koala` i el HAL és
`lib/hal_tkoala/`, que només afegeix el que és seu: **LED verd a GPIO5** (un LED normal, no un WS2812:
s'encén o s'apaga, i el color que l'app demana no hi cap), **cap tecla que el firmware pugui llegir** (l'únic botó és RST, que reinicia el xip) i **targeta microSD als pins HSPI** —CS 15, SCK 14, MOSI 13, MISO 12—,
que és el grup que la serigrafia del fabricant posa al costat de la ranura. El PSRAM és el del
WROVER-B: el xip en té 8 MB i l'ESP32 n'hi mapeja 4, i `heap_limit_kb()` contesta 4 096 només si el xip
respon que en té; una versió WROOM-32 sense PSRAM cau a zero i no promet memòria que no hi és.
**La bateria no s'anuncia**: la placa té carregador i connector, però el divisor no està documentat
pels fabricants i cap lectura s'ha pres al maquinari; el full de camp de docs/95 és on es tancarà.

**I els muntatges són els que són**: el `/rtc` del xip, la flash a `/littlefs` i la targeta a `/sd`, i res
més. Aquesta placa **no té FRAM**, i el camí que el Paper fa servir —«si no és la flash, prova la targeta»—
li donava a `/fram` la targeta sencera: una memòria crua que no hi existeix, amb els fitxers d'algú sota un
nom que promet 256 bytes. `storage()` respon cada muntatge pel seu nom i torna `nullptr` per a la resta, o
sigui que `ls /` i `mounts` no ensenyen ni `fram` ni res que la placa no tingui (docs/70).

### Una pàgina sencera en `gl16` i el gos de les tasques (1.1.21)

El que la placa va ensenyar: una pintada de pàgina sencera en setze grisos (`[I][UI] paint 0,0 540x892 mode 3 gl16`) i, al darrere,
`task_wdt: Task watchdog got triggered … CPU 0: epd_prep, CPU 1: epd_prep`, una i una altra cada cinc segons.

No era cap encallament: **els dos fils `epd_prep` d'epdiy giren a la prioritat més alta mentre escriuen un fotograma** —és com el
perifèric LCD demana les línies— i la tasca IDLE dels dos nuclis no corre mentre dura. Una pàgina sencera en `gl16` en aquest vidre
són de l'ordre de deu segons, o sigui que el gos de cinc segons hi cau sempre. Dues coses:

- **`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30` en aquesta banda** (`sdkconfig.defaults.lilygo-t5s3-idf`), el número que la càmera ja tenia.
  No és `PANIC`: el gos parla i la placa no es reinicia. Segueix vigilant un encallament de debò, que duraria molt més.
- **I epdiy té ara el seu propi termini** (`lib/epdiy/src/output_lcd/render_lcd.c`): cinc segons esperant el torn d'una línia i vuit
  esperant el fotograma. Abans, si el perifèric s'aturava de debò, els fils giraven per sempre i l'espera del fotograma era
  `portMAX_DELAY`: el que quedava era una placa morta que només sortia reiniciant. Ara el fotograma es dóna per perdut, es diu al
  registre i el sistema continua.
- **I el corrent del panell no baixa a mig pintar** (`Epd47::painting_`): `poll()` talla les tensions quan fa dos segons que el vidre
  calla, i una pintada llarga no pot quedar-se sense rails pel camí.

### La M5Stack TimerCamera-F, la primera placa amb càmera (1.0.20)

**No és cap placa de la plataforma**: és `boards/m5-timer-camera-f.json`, un ESP32-D0WDQ6-V3 amb **4 MB de flaix
QIO a 40 MHz i 8 MB de PSRAM QSPI** (el xip en mapeja quatre), perquè el mòdul no és cap dels que la plataforma
porta amb PSRAM. La identitat és `m5-timer-camera-f` i el HAL és `lib/hal_timercam/`, i tot el que aquesta banda
afegeix surt **del full del fabricant** (`docs.m5stack.com/en/unit/TimerCamera-F`, la seva taula PinMap, l'esquemàtic
`Sch_M5TimerCAM` i la seva pròpia llibreria `m5stack/TimerCam-arduino`): res no és una mesura d'aquesta taula.

- **El pany de l'alimentació és GPIO33 i el firmware l'ha d'aguantar**: la cel·la arriba al xip per un latch, i el
  HAL el posa alt al constructor de la plataforma —abans de `app_main`— i el baixa només per apagar-se. Una placa
  que arrenca i no el posa s'apaga tota sola als dos segons de treure el cable (docs/50).
- **El llum d'estat és GPIO2**, una LED plana com la del T-Koala: `led_count()` 1, `led_max()` 255 i el color es perd
  perquè el maquinari no en té.
- **La cel·la va darrere el divisor del fabricant** (GPIO38, ADC1 canal 2): la seva llibreria dona la tensió com
  `raw_to_voltage(raw) / 0.661`, o sigui que el divisor és **1000/661** i no el doble d'una placa qualsevol —amb dos,
  la pàgina de la bateria diria un terç més del que hi ha—. `BatteryPins` va guanyar el divisor per això (docs/50).
- **El rellotge és una BM8563 amb pila al darrere**, al seu propi I2C (**SCL GPIO14 i SDA GPIO12**, que no són els del
  port HY2.0), i és el que fa que l'hora sobrevisqui al cable. El seu `INT` va al circuit d'alimentació i no a cap
  GPIO, com al Paper: **el son profund d'aquesta placa és una apagada de debò** i el que la torna a engegar és el xip
  del rellotge amb l'hora que se li ha armat (docs/60).
- **No hi ha vidre, ni dit, ni tecla, ni ranura**: `display()`, `input()`, `imu()` i el muntatge `/sd` tornen
  `nullptr`, i la manera de parlar-hi és la consola per la UART0 amb el pont FTDI de la placa.
- **La càmera, que és el que aquesta placa és** (1.1.0, docs/47): `camera()` del HAL dona l'`ICamera` amb la cablada del
  fabricant —SIOC G23, SIOD G25, XCLK G27, VSYNC G22, HREF G26, PCLK G21, D0 G32, D1 G35, D2 G34, D3 G5, D4 G39,
  D5 G18, D6 G36, D7 G19, RESET G15, sense PWDN— i el rellotge del sensor a **10 MHz**, que és el número de
  `TimerCam-idf`; el nucli hi té la taula `camera` i el servidor HTTPS, i el que la fa servir és `camera_on_demand`
  (docs/47, docs/50).
- **Qui hi corre**: `camera_on_demand` (l'app d'inici d'aquesta banda, que és la càmera), `luaperf` (mesura i escriu al
  cable) i `rainbow` (el llum). Tota la resta d'apps demana `display` al manifest i el sistema les hi refusa abans de fer
  cap VM (docs/40).

## El llum

Una interfície, dues mides: el Lite té **un** WS2812 i el Matrix **vint-i-cinc** WS2812C de 2020 al
mateix pin. El contracte és el mateix —`count()`, `max_value()`, `fill()`, `pixel()`, `show()`—, i la
política és del nucli i no del driver: qui mana què es pinta és `lib/kernel/src/led.cpp` (docs/30).

| | Lite | Matrix |
|---|---|---|
| Llums | 1 | 25 |
| Sostre d'un canal | 255 | **20** (el número de M5Stack: més brillantor escalfa els LEDs i l'acrílic) |
| Com s'escriu | `neopixelWrite` del core (RMT, tick de 100 ns, GRB) | un sol frame d'RMT amb els 25 llums |
| Cost d'un frame | **30 µs**, bloquejant | **750 µs**, bloquejant |

**Una escriptura per llum no és una opció**: cada escriptura és un frame amb la seva pausa i la tira es
quedaria a la primera. El sostre del canal és una constant de la identitat i no un gust, i el sistema el
fa complir **abans** que res arribi al driver; l'emulador té el mateix sostre perquè el PC no amagui un
límit que la placa té. **I el PC els ensenya**: la finestra de l'emulador té la tira de llums a sota del vidre
—cinc per cinc al Matrix, un punt al Lite i al T-Koala— amb el color del marc que la tira ha enganxat
(0.179.17, docs/85).

**Què diu el llum, i per què hi ha dues capes.** El driver només sap pintar; qui decideix el color és
`lib/kernel/src/led.cpp`, i ho fa en dues capes (docs/30):

- **el sistema**, amb quatre moments i quatre efectes: respiració blanca a l'arrencada, parpelleig blau
  mentre la ràdio treballa, rebot turquesa quan venç una alarma i SOS vermell quan el registre escriu
  un error. L'ordre mana: un error no el tapa una alarma, i una alarma no la tapa la ràdio;
- **l'app**, amb `led.play`: mentre dura, el que diu l'app és el llum, i en marxar es deixa anar (i
  deixar anar vol dir apagar, no tornar al color d'abans).

Els cinc efectes són `breathe`, `blink`, `sos`, `bounce` i `steady`, i **no hi ha cap fil nou**: un efecte és
una funció del temps des que va començar, i el nucli el pinta a final de cada torn demanant-li a
`ILed` només el canvi (docs/30, docs/75). El que això compra és que una animació no pugui anar
endarrerida ni estirada: un torn que arriba tard pinta el frame d'aquell mil·lisegon.

**Un llum encès és corrent**, i per això el motor té tres regles d'estalvi: els efectes tenen un
sostre de nivell (`level`) que no és 255 si no cal; un moment del sistema **sempre s'acaba**; i la
política d'energia no deixa la placa apagar-se mentre el llum té alguna cosa a dir (docs/60).

## Les tecles

L'ATOM té **un botó** a **GPIO39**; la Paper, **tres tecles** a **GPIO38** (la central, que és també el
botó d'encesa), **GPIO37** i **GPIO39** (les laterals). Totes són entrades sense pull-up configurat:
la resistència la porta la placa i prémer les porta a GND. El rebot és de **10 ms**, el mateix que fa
servir la llibreria del fabricant, i es llegeixen **a cada torn del nucli** (cada 20 ms mentre una app
viu), sense cap interrupció: un dit no baixa de 50 ms, i una premuda que no arriba a un torn no és una
premuda.

La **tecla 0 és la principal** —l'única de l'ATOM, la central de la Paper— i és l'única que compta el
gest de tancar; les laterals són de l'app (docs/30).

**I cada tecla diu on és**, perquè una app doni una funció a una posició i no a un número. El model és
el d'una capsa: la placa té **sis cares** i la tecla és en una d'elles, en un dels **cinc llocs** de la
cara. A sobre, la tecla diu **com està feta** i a quin **component** pertany (docs/30):

| | ATOM (Lite i Matrix) | Paper |
|---|---|---|
| Tecles | 1 | 3 |
| Cara | `top` (el botó gran de dalt) | `right` (el dial del costat dret de la pàgina) |
| Lloc | `centre` | `centre` (la central), `up` i `down` (les altres dues, que són el **damunt i el sota** del dial) |
| Com està feta | `simple` | `compound` |
| Component (`group`) | 0 | 0 per a les tres: **és un sol dial** |

El `kind` no és decoració: el botó de l'ATOM i les tres posicions del dial de la Paper són el mateix
contacte i no són la mateixa cosa de tocar, i una app que dibuixi un menú ha de saber si té un botó o
tres posicions d'una roda.

## El sensor inercial (Matrix)

El Matrix porta un **MPU6886** de sis eixos —acceleració i gir, **sense brúixola**— a la I2C interna:
SDA a **GPIO25**, SCL a **GPIO21**, **100 kHz**, adreça **0x68**, i `WHO_AM_I` (0x75) ha de contestar
**0x19**. Una lectura són **14 octets seguits** des de 0x3B:

| Magnitud | Escala | Aritmètica |
|---|---|---|
| Acceleració | ±2 g | 16 384 comptes per g |
| Gir | ±250 °/s | 131 comptes per grau per segon |
| Temperatura | — | 326,8 comptes per grau, amb +25 °C de desplaçament |

- **Les tres coses vénen juntes** perquè són a la mateixa ràfega de registres: agafar-les en dues crides
  és dues mostres de dos instants diferents (docs/30).
- **El xip pot no contestar**: és un xip en un bus compartit, i la crida torna `false` en comptes de
  quedar-s'hi.
- **El sentit de cada eix en aquesta placa no s'ha mesurat** (docs/90). Qui n'hi depengui ho ha de poder
  comprovar en un segon: per això una app que imprimeixi `imu.read()` dona els números a la consola.

## La ràdio

**El sistema parla amb `esp_wifi` directament; la classe WiFi d'Arduino no s'inicialitza mai.** No és un
gust: `WiFiGeneric` respon **cada** `ARDUINO_EVENT_WIFI_SCAN_DONE` amb `_scanDone()`, que llegeix la
llista d'escaneig i la **allibera**, i `wifi_prov_mgr` la llegeix pel seu compte dins del seu propi
gestor. Dues biblioteques volent la mateixa llista deixen el telèfon amb el que sobra.

Al HAL hi ha `esp_netif_init`, el bucle d'esdeveniments, `esp_wifi_init` i `esp_wifi_start`, i **l'estat
de l'estació surt dels esdeveniments** (`WIFI_EVENT_STA_CONNECTED`, `WIFI_EVENT_STA_DISCONNECTED`,
`IP_EVENT_STA_GOT_IP`), no de `WiFi.status()`. Les llibreries de xarxa d'Arduino estan fora del build
amb `lib_ignore` (docs/80).

Regles que això imposa i que el codi compleix:

- **Una feina a la vegada.** Escanejar, connectar i provisionar no es barregen; quan una és en marxa,
  `net::busy_with()` diu quina és (`scanning`, `connecting`, `provisioning`) i la resta respon `E_BUSY`
  amb aquest nom.
- **`esp_wifi_set_mode()` reinicia el controlador.** Una connexió demanada just abans d'aquell reinici es
  perd **sense error i sense cap esdeveniment**. Per això hi ha un sol lloc que decideix l'associació
  (`ask_station()`): si el controlador encara no és en mode estació, es canvia el mode i la connexió es
  demana a `WIFI_EVENT_STA_START`, que és el moment en què ja és a punt; si ja hi és, es demana de
  seguida.
- **La placa té el seu propi registre de la xarxa.** `esp_wifi` pot tenir credencials d'un firmware
  anterior —la partició `nvs` no s'esborra en tornar a flashejar—, i creure-se-les vol dir dir que hi ha
  xarxa quan no n'hi ha. El sistema només creu el seu registre (`lunoknet/ssid`), que s'escriu quan una
  xarxa contesta. **La llista de xarxes viu a la NVS del sistema** (`lunoknet/list`, una línia per xarxa
  amb el nom, un tabulador i la clau; i `lunoknet/last`, el nom de l'última que va anar) i és la font de
  la veritat: la còpia del driver és la comoditat que fa que `wifi_start_stored` segueixi dient la veritat
  (0.200.47).
- **Connectar amb la xarxa desada és cosa del driver.** `WiFi.begin()` d'Arduino sense arguments no
  connecta (respon `WL_CONNECT_FAILED` de seguida): el que connecta és `esp_wifi_get_config` +
  `esp_wifi_connect`, i és el que fa `wifi_start_stored`. **Però des de la 0.200.47 qui connecta és la
  volta per la llista**: `wifi_start(ssid, clau)` per a cada xarxa, que és una funció que ja hi era, i el
  driver només s'usa quan la llista és buida (una placa que només ha vist un telèfon).
- **Les comandes que esperen es poden aturar.** `wifi stop` talla la feina que hi hagi i treu la placa
  de la xarxa; `wifi forget` primer atura i després esborra, perquè esborrar és la decisió de la persona
  i val més que la feina que hi havia en marxa. **I des de la 0.200.47 pot esborrar-ne una**: `wifi forget
  <ssid>` treu aquella de la llista, i la resta s'hi queden.
- **Encendre la ràdio a cada arrencada és una decisió d'energia, no un descuit.** Una placa que ha desat
  una xarxa arrenca amb `network: <ssid>` i `state: off`; qui la vol connectada ho demana (`wifi
  connect`) (docs/75).

### La volta per la llista de xarxes (0.200.47)

L'amo: *«vull que es puguin guardar varies i que connecti a la primera que li funcioni, la llista ha de tenir un "punter" que
apunti a l'ultima que ha funcionat. Una llista circular, que es recorre un sol cop a cada intent, si no es troba una wifi
coneguda es deixa d'intentar»*.

- **Vuit xarxes i un punter.** La llista és a la NVS (`lunoknet/list`) i el punter és el nom de l'última que va contestar
  (`lunoknet/last`). És l'única memòria del sistema: no hi ha comptador de vegades ni de temps, i el punter no es mou quan es
  demana la connexió sinó **quan una xarxa contesta**.
- **Una volta i prou.** `net::connect_stored` comença pel punter, prova cada xarxa **un sol cop** i para a la primera que
  s'aixeca. Quan s'han demanat totes les de la llista, la resposta és `E_NONET` i s'atura: no hi ha reintents ni esperes
  llargues. La que falla o no contesta a temps passa el torn a la següent; la que el driver refusa de seguida no gasta el torn
  de ningú.
- **`wifi add` desa i prova**, i la volta comença per la que s'acaba de donar —si funciona, el punter hi va; si no, la resta de
  la llista té la seva oportunitat—. El missatge diu **la que ha contestat** i no la que s'ha escrit.
- **`wifi` diu el nom i la clau de cada xarxa** (0.200.49, l'amo: *«jo la vull amb la resta de les wifis i com unaltre
  qualsevol. Vull també la clau»*): la clau és un camp d'una xarxa com el nom, o sigui que el llistat les ensenya totes dues en
  dues columnes i una xarxa sense clau diu `(open)` en lloc d'un buit que no es pot distingir d'un error. **La provisió d'un
  telèfon entra aquí com qualsevol altra**, amb la seva clau, i es pot comprovar, connectar i esborrar com la resta.
- **`wifi connect [ssid]`** comença pel punter, o per la que una persona anomena. **`wifi forget [ssid]`** en treu una o les
  buida totes, i si la que marxa és la que el driver té a la flash, la còpia també se'n va: una placa que digués `network:
  casa` després de `wifi forget casa` seria una placa que menteix.
- **Els reintents de sempre es queden per a la connexió d'una app** (`net.connect(ssid, clau)`), que no passa per la llista:
  allà el que falla és una xarxa i tres intents amb la mateixa segueixen tenint sentit.
- **La xarxa d'un telèfon també entra a la llista** (0.200.48, l'amo: *«no podem obtenir la clau durant l'aprovisionament?»*
  — sí: `esp_wifi_get_config` la té, perquè el `wifi_prov_mgr` la deixa al driver i no a nosaltres—). Quan la provisió diu
  `kDone`, el sistema pregunta el **parell sencer** al driver (`INet::wifi_stored_pair`, que té definició per defecte perquè una
  banda que no el sàpiga respondre no canviï res), el desa a la llista i fa la volta començant per ell. A partir d'aquí hi ha
  **una sola llista i un sol punter**, i `wifi forget <ssid>` esborra el que una persona veu. I una placa que ja tenia xarxa
  desada abans d'aquesta versió la recull la primera vegada que li cal, o sigui que no es perd res.

### Escanejar

`wifi_scan_start` i `wifi_scan_done` no esperen, i `wifi_scan_count` diu quants registres se'n poden
llegir. La llista que rep una app és **la taula pròpia del HAL**, copiada del controlador: la del
controlador la pot buidar qualsevol altre component que pregunti, i una llista que desapareix no és una
llista. Una xarxa que no diu el nom surt com a `(hidden network)`: una entrada que s'amaga és igual que
un escaneig que no ha tornat res.

### Provisioning: el component d'Espressif, sense inventar

El provisioning és el component **`wifi_provisioning`** de l'ESP-IDF amb **Security 1** (una paraula de
proof of possession), que és el que esperen les apps **ESP BLE Provisioning** i **ESP SoftAP
Provisioning** d'Espressif. No hi ha protocol propi ni cap endpoint inventat.

| | Bluetooth (`provision`) | `provision softap` |
|---|---|---|
| Transport | `wifi_prov_scheme_ble` sobre **Bluedroid** | `wifi_prov_scheme_softap` |
| Per què | és el que recomana el fabricant del xip i no treu el telèfon de la seva xarxa | no necessita Bluetooth |
| La ràdio | només l'anunci | AP+STA, i **mDNS** perquè el telèfon trobi el servei |
| El nom que anuncia | el que diu **la placa** (`PROV_xxxxxx`, dels últims octets del MAC) | el mateix |

- **Qui mana del nom és la placa.** El nom viatja en un buffer que passa el nucli i és el mateix que
  anuncien la ràdio i el QR: si el QR digués un nom i l'anunci un altre, el telèfon no trobaria res.
- **mDNS no és opcional a SoftAP**: si no està engegat, el codi d'Espressif només escriu un avís i
  continua, i el resultat és un telèfon connectat a l'AP que no troba el servei. S'inicialitza abans
  d'obrir l'AP i s'anuncia **després** que l'AP és a dalt.
- **El QR surt al port sèrie** (`lib/qr`, nivell M, `{"ver":"v1","name":…,"pop":…,"transport":…}`) amb
  l'etiqueta de l'app que toca segons el transport. Si el payload no cabés en un símbol, s'escriu el text
  perquè la persona el pugui teclejar.
- **El component es plega en acabar.** `wifi_prov_mgr_deinit()` a `WIFI_PROV_END`: sense això el gestor
  segueix viu amb la ràdio en AP+STA i el prompt no torna. El que queda després és una associació com
  qualsevol, amb el seu termini curt.
- **El Bluetooth s'encén quan algú el demana i s'allibera en acabar**: `bt_ready()` fa el controlador i
  Bluedroid, i l'esquema els deixa anar. Una placa que no es provisiona mai no paga la pila en heap,
  només el codi al binari.
- **El mode del controlador ha de ser el de la configuració**: aquest build és BTDM
  (`CONFIG_BTDM_CTRL_MODE_BTDM=y`) i demanar `ESP_BT_MODE_BLE` amb una configuració BTDM dona
  `ESP_ERR_INVALID_ARG`. El HAL ajusta el camp `mode` de la configuració i després fa
  `esp_bt_controller_enable(ESP_BT_MODE_BLE)`.
- **`btInUse()` el defineix aquest projecte.** `initArduino()` fa
  `if (!btInUse()) esp_bt_controller_mem_release(ESP_BT_MODE_BTDM)`, i al nucli hi ha **dues**
  definicions weak d'`btInUse()` —una que diu que no i una que diu que sí—, o sigui que quina queda al
  binari depenia de l'enllaçador i, amb la que diu que no, la memòria del controlador s'alliberava i
  `esp_bt_controller_init` contestava `ESP_ERR_INVALID_STATE`. El nostre HAL en defineix una de
  **forta** que diu que sí, que és el ganxo que el mateix nucli documenta. El preu és que la memòria del
  controlador queda reservada sempre (docs/75).
- **Una sola feina amb la ràdio, i el controlador no s'ha de quedar a mitges**: quan el gestor ha
  acabat, la ràdio torna a ser del sistema i es diu (`prov: the radio is ours again`).

### NTP

`net.ntp` i `ntp` posen el rellotge amb l'`esp_sntp` de lwip. El client posa el rellotge del sistema ell
mateix i el nucli li diu l'hora al rellotge **una altra vegada** per la via de sempre
(`IClock::set_epoch_ms`), perquè la banda falsa no té lwip i les dues han de fer el mateix camí
(docs/60). Sense xarxa es refusa **a l'acte** amb `E_NONET`: un servidor de temps no contesta si no hi
ha xarxa, i esperar el termini sencer per saber-ho és fer perdre el temps a qui ho demana.

## El Bluetooth, que és un teclat (0.190.179)

L'amo: *«afegeix bluetooth al projecte, anem a fer un experiment»*, i tot seguit *«Segur que no te nimble?»*. La ràdio d'aquest xip pot
fer una sola cosa que aquest sistema necessiti —**ser un teclat** per a un mòbil o un ordinador—, i no és una xarxa: no hi ha res a
connectar, hi ha caràcters a escriure. Per això no viu a `net` sinó a `hal::IBluetooth`, i la política viu a `kernel::bt`.

- **NimBLE i no Bluedroid**. La pila del fabricant costa **684 KB de flash i uns 50-70 KB de heap** (mesurat el 31/10, docs/75) i en un
  xip sense PSRAM no hi són —el Wi-Fi ja no arrenca amb 43 KB lliures—. Amb NimBLE el binari de l'ATOM passa d'**1 516 693 B a
  1 759 081 B** (+233 KB) i la RAM estàtica de **71 124 B a 88 456 B**, o sigui que la ranura de 2,5 MB encara té 865 KB per créixer.
  La ràdio s'inicialitza en **BLE-only** (`CONFIG_BTDM_CTRL_MODE_BLE_ONLY`), que és l'única cosa que un teclat necessita i estalvia la
  meitat Classic del controlador.
- **El perfil HID s'escriu aquí** perquè `esp_hid` d'aquesta IDF només té transport per a Bluedroid: el seu `CMakeLists.txt` enllaça
  `ble_hidd.c` sota `CONFIG_BT_BLUEDROID_ENABLED`. A `lib/hal_esp32/src/bluetooth.cpp` hi ha el servei **0x1812** amb el report map de
  sis tecles, el report d'entrada (0x2A4D), el protocol mode, el boot report i el descriptor de report; a l'anunci hi van el nom, el
  servei i **l'aparença de teclat (0x03C1)**, que és el que fa que un mòbil ensenyi un teclat i no un «dispositiu desconegut».
- **L'aparellament és Just Works amb bonding**: un teclat no té pantalla per ensenyar un número, i el vincle es desa a la NVS perquè
  duri més enllà d'una apagada.
- **El ràdio mana sobre la son**. Un son lleuger atura els rellotges que viu el link, o sigui que `wants_the_chip_awake()` és una de les
  portes de `power::open_the_sleep`: mentre el teclat és engegat el torn espera despert com abans de la 0.190.63, i el `bt on` ho diu.
- **Les bandes que no en porten no paguen res**: tot el ràdio viu sota `CONFIG_BT_ENABLED` i la resta del fitxer són respostes que diuen
  que no, o sigui que el devkit i el T-Koala compilen igual i el prompt els diu `this board has no radio` (docs/30). Les
  que en porten són **tres**: l'**ATOM** (i el Matrix, que és el mateix firmware), la **T5S3 Pro** i la **Paper**. Les dues últimes
  no heretaven res del `sdkconfig.defaults` de l'ATOM i el `CONFIG_BT_ENABLED` no hi era enlloc: el T5S3 el va tenir a la 0.190.198 i
  la Paper a la 0.190.201 (docs/85).

### I l'altra direcció: el Bluetooth amfitrió (0.190.188)

L'amo: *«Ja tenim bluetooth HID device, fem el Bluetooth HID Host»*. La mateixa ràdio, amb la placa **amfitriona** i el teclat d'algú
altre. `esp_hid` té host, i és el de Bluedroid, que en aquest xip no hi cap; o sigui que el camí és el mateix que al device: **GATT a
mà**, ara com a client.

- **El rol ja hi era**: `CONFIG_BT_NIMBLE_ROLE_CENTRAL=y` és el default de NimBLE i ja viatjava al binari, o sigui que el GATT client i
  el link central no costen ni una línia de `sdkconfig`. El que s'ha escrit és el client: explorar (`ble_gap_disc`), connectar
  (`ble_gap_connect`), descobrir el servei **0x1812**, descobrir-ne les característiques i els descriptors, i subscriure's al report.
- **El boot protocol és el que estalvia el parser**: s'escriu `0x00` al **Protocol Mode (0x2A4E)** i el teclat envia el report de
  **vuit bytes** de tota la vida —modificadors, un byte de reserva i sis Usage IDs— en lloc del report que descriu el seu report map. Un
  teclat que no l'accepta ho diu al registre i els seus reports es llegeixen igual, que és el que passa quan el report és el mateix de
  vuit bytes.
- **La lligadura, si el teclat la vol**: la subscripció es refusa amb `Insufficient Authentication` i el que es fa és
  `ble_gap_security_initiate` i esperar l'event `ENC_CHANGE`, que és qui torna a demanar la subscripció. No es reintenta en bucle.
- **Les tecles van pel camí del cable**: la ràdio dona els vuit bytes i prou; qui en fa text és `kernel::bt`, que tradueix Usage ID a
  caràcter amb **la mateixa taula del device girada** (`key_of`, sense una segona taula que es desdigui) i crida **`shell::feed`**. O
  sigui que el prompt, les apps, l'editor de línia, les fletxes, `Ctrl+D` i `Escape` són exactament els del port sèrie, i el teclat de
  l'aire no inventa un segon dialecte de tecles.
- **El que no fa**: no es reconnecta sol. L'amo ho va triar així (*«la persona tria»*): `bt scan` escolta tres segons i en fa la llista,
  `bt pair <n>` es queda amb un, i `bt forget` esborra el vincle de les dues bandes. Un prompt que es lliga sol a un aparell que passava
  per allà és un prompt que no pregunta.
- **I el pany del son també mana per aquest costat**: `wants_the_chip_awake` és cert mentre hi ha un teclat lligat encara que el teclat
  virtual d'aquesta placa estigui apagat, perquè un link que dorm no és un link.
- **Quant costa**: **+8 192 B** de flash a l'ATOM (de 1 852 848 a 1 861 040 B, o sigui del 70,7 % al 71,0 % de la ranura). El heap d'un
  link BLE és d'un parell de kilobytes i es paga quan hi ha un teclat, no a l'arrencada.
- **I el que no s'ha pogut provar aquí**: la placa de debò. Des de la 0.190.200 l'emulador **sí que té ràdio** —una de mentida, amb una taula
  d'aparells i un teclat de l'altre cap que escriu pel camí de debò— quan el model la porta al seu build, o sigui que `bt scan` i `bt pair`
  es poden mirar al PC; el que segueix demanant un teclat a la mà és el maquinari: la pila de NimBLE, la lligadura amb un mòbil i el que aquell mòbil
  en fa de veritat (docs/85).

#### Els dos costats tenen nom (0.190.192)

L'amo: *«si poso bt on només veig el teclat … Fem-ho bé»*. La ràdio té dos extrems que es deien amb una sola paraula, i ara es diuen per
seu:

```
bt                       l'estat de les dues meitats, en tres o quatre línies
bt dev [on|off]          aquesta placa com a dispositiu: un teclat i un ratolí
bt dev forget            oblidar l'altre cap (i cal treure'l de la seva llista)
bt dev move <dx> <dy>    moure el cursor de l'altre aparell (la prova de l'enllaç)
bt dev click [left|right|middle]
bt dev beacon [on|off]    aquesta placa com un iBeacon, en lloc del teclat
bt dev battery [on|off]   el nivell de la bateria, llegible i notificat per BLE
bt dev console [on|off]   la shell d'aquest sistema per BLE, el mateix que el sèrie
bt dev beacon <uuid> [<major> [<minor>]]  canviar la identitat del beacon
bt dev beacon power <dbm>  el senyal que hauria de donar a un metre
bt host [on|off]         aquesta placa com a amfitriona, sense oferir-se a ningú
bt host scan [segons]    qui hi ha a l'aire
bt host pair <n>         quedar-se amb un
bt host reconnect        tornar al que ja s'hi havia lligat
bt host forget           esborrar els vincles
bt type <text>           escriure a l'aparell de l'altre cap
```

**`bt` diu les dues meitats**: `this board is: a keyboard, offered` i `on the other side: a keyboard writing into this console` (o
`free`).

**I les paraules curtes es van haver de desdir** (0.190.194, l'amo: *«bt off ho apaga tot, bt on no encén ni dev ni host, que s'han
d'activar a ma cadascun: bt dev on. Si es posen a off tant dev com host, bt ha de ser off»*): un `bt on` que ho encenia tot era el mateix
embolic que el `bt on` vell, o sigui que **`bt on` no encén res** —di les dues portes que hi ha— i **`bt off` apaga el dispositiu i
l'amfitrió**. I **`bt` diu `off` només quan ho són tots dos**: `on, a keyboard`, `on, a host`, `on, a keyboard and a host`, amb el que
estigui connectat afegit a la frase. Per saber-ho calia una cosa que el HAL no tenia —**si el costat amfitrió s'ha demanat**, perquè la
ràdio engegada pel dispositiu no vol dir que algú escolti— i és `host_is_up`: cert a `host_on`, a explorar, a aparellar i a tornar-hi, i
fals a `host_off`.

**`bt host off` baixa la ràdio només si el dispositiu també és fora**: les dues meitats comparteixen la pila de NimBLE i matar-la per una
banda seria tancar l'altra.

### La bateria i la consola per BLE (0.196.0)

**Dos serveis de la taula de GATT que es poden obrir i tancar** (l'amo: *«Afegeix al bt dev battery on/off per notificar la batería»* i
*«bt dev console on/off per exposar la shell de sistema (el mateix que es veu via serial, però per ble)»*).

| Servei | UUID | Què fa |
|---|---|---|
| **Battery Service** | `0x180F`, nivell a **`0x2A19`** | el percentatge, llegible i notificat. És el servei estàndard del Bluetooth: un telèfon o un rellotge ja el sap llegir sense cap app |
| **Nordic UART Service** | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, amb **`…0002`** per escriure-hi i **`…0003`** per rebre'n notificacions | la shell del sistema: el que s'hi escriu entra a `shell::feed` i el que la consola escriu en surt |

**Tancats no contesten, i això és el commutador**: els serveis són a la taula des del primer aparellament —NimBLE no deixa afegir-ne un
després d'arrencar l'amfitrió (`ble_gatts_mutable` és fals)— o sigui que el que es tria no és que hi siguin sinó què fan: amb el de la
bateria tancat el nivell es llegeix **zero** i no surt cap notificació; amb el de la consola tancat una escriptura es refusa
(`WRITE_NOT_PERMITTED`) i no arriba a cap shell.

**La consola és «el mateix que el sèrie», i es fa amb un mirall**: `pal::IConsole::mirror()` dona una segona boca al que surt pel
filferro —el prompt, la resposta d'una ordre i el registre quan `verbose` el posa aquí—, i el nucli el connecta a la ràdio quan es fa
`bt dev console on`. **El mirall no pot bloquejar la consola** (una placa que espera la ràdio per escriure el prompt és una placa que no
té prompt) i **no es pot alimentar de si mateix**: el PAL no el crida mentre ja hi és a dins, que és el que impedeix que una línia del
registre escrita pel camí de la notificació torni a entrar-hi.

**El nivell de la bateria el llegeix el nucli, no la ràdio**: un indicador és un xip en un bus i la ràdio no en sap res. El torn mira si
el servei és obert i, cada deu segons, llegeix el gauge amb `power::battery` i només diu el número si ha canviat —o sigui que el que
costa en un torn és un rellotge i una comparació (docs/30, docs/50).

**I els dos necessiten que la placa es pugui aparellar**: si el costat dispositiu és apagat, `bt dev battery on` i `bt dev console on`
l'encenen i ho diuen, perquè un servei que ningú no pot veure és un commutador que no fa res (docs/30).

**El que un commutador canvia de debò és l'anunci, i l'anunci s'ha de tornar a posar a l'aire** (0.200.7): l'UUID de la consola només hi
és mentre és oberta, i un anunci posat amb la taula de d'abans és un telèfon que no ensenya la placa a la seva llista. `battery_on`,
`battery_off`, `console_on` i `console_off` refan l'anunci —**només si no hi ha ningú connectat**, perquè connectats no s'anuncia i
demanar-ho deixa una línia que diu que el teclat no s'ofereix quan sí que hi és; en marxar l'altre, l'esdeveniment de desconnectar ja el
torna a posar.

**I el canvi de serveis s'hi diu** (0.200.7, l'amo: *«quan s'activen o desactiven devs bluetooth s'envia l'update de changed d'avis per
bluetooth?»* — la resposta era que no, i no perquè no calgués sinó perquè no hi era). La taula de GATT no canvia mai, o sigui que cap
client no ha de tornar a descobrir res; el que passa és que un telèfon que ja havia descobert no torna a mirar, i
`ble_svc_gatt_changed(0x0001, 0xFFFF)` —la **indication de Service Changed (`0x2A05`)** del servei d'atributs genèrics (`0x1801`)— és
l'única cosa que el Bluetooth té per dir-l'hi. Només la rep qui n'ha escrit el CCCD; a qui no l'ha escrita no li arriba res i tampoc no
li cal.

### Tot obert de sèrie, i la consola només per a qui s'ha aparellat (0.200.10)

L'amo: *«vull que totes les funcions bt dev estiguin disponibles per defecte»*. El teclat i el ratolí ja hi eren (`bt::start`, que és
una ràdio i un anunci); el que s'ha obert a l'arrencada —a `cfg::start_the_radio`, després del vidre i no abans— és el **nivell de la
bateria** i **la consola**: dues funcions que fins avui s'havien de descobrir amb `bt dev battery on` i `bt dev console on`. `bt dev
... off` les tanca per a la resta de la sessió i `cfg bt off` no n'obre cap.

**I la consola no va oberta a qui passi**: la característica on s'escriu és la shell del sistema, o sigui que escriure-hi és escriure
ordres. Porta `WRITE_ENC` i `min_key_size` 16, que volen dir **enllaç xifrat** —el que hi ha quan l'altre costat s'ha aparellat amb
aquesta placa—, i un telèfon que només connecti sense aparellar-se rep la negativa i el registre ho diu. Fins avui la consola s'obria
a mà i quedava a l'abast de qualsevol que connectés, que és el que no pot ser quan viu encesa.

**I el beacon, allà on la ràdio el pot portar amb el teclat** (0.200.11). El problema és el paquet: un anunci de llegat és **un sol
contingut** de trenta-un bytes, i un iBeacon ha de ser **no connectable** (un beacon que accepta un enllaç no és un beacon) mentre el
teclat ha de ser connectable i portar l'aparença i l'UUID del HID. Són dos modes contradictoris del mateix anunci.

L'**ESP32-S3** (aquesta placa) porta BLE 5 i el controlador té **conjunts d'anunci múltiples**, o sigui que amb
`CONFIG_BT_NIMBLE_EXT_ADV` hi ha **dos anuncis alhora**: la instància 0 és el teclat (PDU de llegat, la que entenen els telèfons de
sempre) i la instància 1 el beacon (PDU estesa). Només una instància pot ser de llegat, i per això la del teclat és la que ho és. El
beacon s'encén sol a l'arrencada amb **la identitat d'aquesta placa**: els deu primers bytes són de la casa (`lunokOS` en ASCII i un
byte de versió) i els sis últims són l'adreça de la ràdio, o sigui que dues plaques no s'anuncien igual i el que es llegeix amb `bt dev
beacon` és el d'aquesta. `bt dev beacon off` el para i el teclat no se n'assabenta.

A l'**ESP32** (l'ATOM i el Paper) no hi ha BLE 5: allà el beacon segueix **prenent el torn** del teclat mentre dura, i per això el nucli
no l'encén de sèrie —`bt::beacon_can_live_with_the_keyboard()` és el que ho pregunta i el que fa que una placa sense teclat no sigui
mai el que surt d'un `cfg bt on`—. El camí de llegat del fitxer és el de sempre (docs/50).

### Una placa sense vidre no s'ofereix com a teclat (0.200.12)

L'amo: *«en les plaques sense pantalla no emetis teclat ni mouse per defecte»*. El teclat d'aquest sistema és una **banda de tecles al
vidre** i el ratolí és el **dit que arrossega** per la pàgina: una placa sense pàgina no té res a escriure ni res a puntejar, o sigui que
oferir-se com a teclat seria oferir una cosa que no pot fer. `cfg::start_the_radio` ho mira amb `LUNOK_GLASS` —la mateixa línia del
`board/identity.h` que decideix si el nucli porta `no_glass.cpp`— i no crida `bt::start`.

**El que no es fa és apagar res a mà**: `bt dev on` continua oferint el teclat si una persona ho demana, i l'ajust `cfg bt on` segueix
obrint el que aquella placa sí que pot donar. I allà on no hi ha teclat, **el beacon sí que s'encén de sèrie**: el que el feia fora era
prendre-li el torn a l'anunci del teclat, i sense teclat no hi ha cap torn a prendre. Una placa sense vidre que s'anuncia com un beacon és
exactament el que pot fer de bo.

**I de fàbrica ve encesa a les que no tenen vidre** (0.200.13): the switch of `cfg bt` is `off` on a board with a glass —a keyboard costs a
radio and the naps it takes away, i el que no es demana no es paga— and **`on` on a board without one**, perquè allà no estalvia res a ningú:
no hi ha pàgina, no hi ha teclat de la pàgina i no hi ha res a puntejar, o sigui que el que li queda del Bluetooth és el que dona. Una ATOM
verge arrenca, doncs, amb el beacon a l'aire i la consola i el nivell de la bateria oberts; una T5S3 verge arrenca amb `bluetooth: off` fins
que una persona ho demana.

| | teclat i ratolí | bateria | consola | beacon |
|---|---|---|---|---|
| **amb vidre i BLE 5** (el T5S3) | sí | sí | sí | sí, en segona instància |
| **amb vidre i BLE 4.2** (el Paper) | sí | sí | sí | no: prendria el torn del teclat |
| **sense vidre** (l'ATOM) | **no** | sí | sí | sí: no hi ha cap torn a prendre |

Provat a l'emulador amb `-DLUNOK_GLASS=0` (el header deixa donar la resposta de fora a propòsit): amb l'ajust desat a `on` surt
`the beacon of this board is in the air` i `services: battery on, console on`, i **cap** `the keyboard and the mouse are on`; amb el
build de sempre, el teclat hi torna a ser (docs/50).

### L'iBeacon (0.194.0)

**El mateix anunci, amb un altre contingut** (l'amo: *«pots integrar això (iBeacon) al ble dev? `ble dev beacon on`»*, amb el tutorial de
Mynewt). Un iBeacon no vol enllaç ni porta mapa de reports: el que fa és repetir quatre números a l'aire perquè un telèfon situï la placa
a l'espai.

**El format és el de Apple i el fa la pila**: `ble_ibeacon_set_adv_data(uuid, major, minor, measured_power)` de NimBLE, que és el que fa
servir el tutorial de Mynewt, escriu els vint-i-cinc bytes de dades de fabricant i les banderes:

```
02 01 06   les banderes: descobrible en general, i sense BR/EDR
1A FF 4C 00 02 15  <UUID 16 B>  <major 2 B BE>  <minor 2 B BE>  <potència 1 B amb signe>
```

`4C 00` és Apple com a identificador de companyia, `02 15` és la marca d'iBeacon, i la potència és el senyal calibrat a un metre en dBm
(`-59` de sèrie aquí). Trenta bytes dels trenta-u que caben en una advertise de llegat: **per això un iBeacon no porta nom**.

**El que és decisió d'aquesta casa**:

- **Una advertise de llegat és un sol contingut**, o sigui que el beacon i el teclat no poden ser a l'aire alhora: `bt dev beacon on`
  pren el torn i el teclat queda apagat però no oblidat, i `bt dev beacon off` el torna a posar si era engegut. `bt dev on` amb el beacon
  a l'aire **es refusa i ho diu**, en lloc de treure'l sense avisar. `bt dev off` i `bt off` s'emporten les dues coses.
- **No és connectable** (`BLE_GAP_CONN_MODE_NON`) i **no té resposta d'exploració**: un iBeacon que accepta un enllaç no és un iBeacon, i un
  que contesta al `SCAN_REQ` és un aparell que una persona pot confondre amb el teclat.
- **La identitat de sèrie és d'aquesta casa**: `6c756e6f-6b4f-5321-0000-000000000001` —`lunokOS!` en bytes i després zeros—, `major` 1,
  `minor` 1 i `-59 dBm`. Un UUID de proximitat no es registra enlloc; el que ha de fer és no coincidir amb el d'una altra cosa que una
  persona ja tingui, i per això es pot canviar: `bt dev beacon <uuid> [<major> [<minor>]]` (amb o sense guions) i `bt dev beacon power
  <dbm>`. **Canviar qualsevol dels quatre el torna a engegar amb els altres tres com eren**, i un UUID que no ho és deixa el beacon com
  estava.
- **La ràdio no s'apaga mentre el beacon dura**: `wants_the_chip_awake()` és cert amb el beacon, o sigui que el torn no obre el pany de la
  becaina —un anunci que dorm és un anunci que no hi és—. Quan s'apaga i no hi ha res més, la pila baixa i els kilobytes tornen, com amb el
  teclat (docs/60, docs/75).
- **El que no es fa**: no hi ha persistència (el beacon viu fins que la placa es reinicia o `bt dev beacon off`), ni `major`/`minor`
  aleatoris, ni l'Eddystone (que és un altre format i una altra decisió).

### Un sol mapa: el teclat i el ratolí, sempre (0.191.0)

L'amo: *«i no podem anunciar els dos dispositius sempre? després que hi hagi una app de teclat o de mouse és indiferent, treu del bt dev
<device> on/off fes-lo bt dev on/off i es publiquen sempre ambdós»*.

**El que hi havia** (i per què es va deixar de fer): des de la 0.190.193 la placa era **un teclat o un ratolí i es triava**, i des de la
0.190.204 hi havia un tercer mode, `both`, amb els dos reports i report IDs. La tria tenia un preu que no es veia fins que un telèfon hi
era: **un mapa nou no cap en un vincle vell**. L'amfitrió llegeix el report map quan aparella i no el torna a llegir mai, o sigui que
canviar de mode volia dir esborrar el vincle de l'altre cap i tornar a aparellar —i, entremig, la placa podia quedar-se amb el mapa d'una
banda i el vincle de l'altra, que és el «connecta però no envia» que l'amo va veure una vegada i una altra—.

**El que hi ha ara**: un sol mapa, sempre el mateix, amb els dos reports i els seus IDs.

| | |
|---|---|
| Report map (`0x2A4B`) | el del teclat **i** el del ratolí, amb `Report ID 1` i `2` — el de `kBothReportMap`, llegeixi's quan es llegeixi |
| Reports d'entrada | **8 bytes** pel teclat (modificadors, reservat i sis tecles) i **4** pel ratolí (botons, x, y i roda), cadascun per la seva característica. **L'ID no hi és dins**: el porta el descriptor *Report Reference* de cada característica |
| Descriptor de referència (`0x2908`) | 1 al teclat i 2 al ratolí |
| Aparença de l'anunci | `0x03C1`, teclat: el Bluetooth no té cap paraula per a «les dues coses» i el que aquesta placa fa sobretot és escriure |
| Boot protocol | **no**: un aparell amb report IDs no el pot servir, i el que el volia era el teclat d'un PC abans del sistema operatiu |

- **No hi ha res a triar ni res a tornar a anunciar**: `bt dev on` encén el dispositiu i `bt dev off` l'apaga. L'aparença, el mapa i el
  servei són els mateixos sempre, o sigui que **cap canvi de la placa no invalida un vincle** —que és el motiu de debò d'aquesta feina—.
- **El que una app faci amb la placa és cosa de l'app**: `apps/btkbd` escriu tecles i `apps/bthid` mou el punter, i el que l'altre aparell
  va llegir quan va aparellar serveix per a les dues. Canviar d'app **no demana tornar a aparellar**.
- **El moviment és relatiu i el report de repòs va darrere del de moviment**, o sigui que el cursor es queda quiet quan el dit s'atura; i
  el report d'un ratolí porta de **−127 a 127**, o sigui que un moviment més gran es fa en més d'un report i ho parteix el sistema
  (`bt::move_for_a_page`) en lloc de refusar-lo.
- **El clic és pressió, trenta mil·lisegons i deixar anar**, la mateixa forma que una tecla: un botó premut per sempre és el que l'altre cap
  veu si no es deixa anar.
- **Els llums del teclat** (`0x2A32` i el report de sortida) són cinc bits en un byte i prou: el report de sortida té la seva pròpia
  característica amb la referència `(1, sortida)`, i el que arriba és el byte de les llums sense cap ID al davant.

#### El report no porta l'ID (0.191.3)

L'amo, amb el mapa dels dos reports a la placa: *«el Mouse no va bé… Només es mou verticalment i horitzontalment… tenia pinta d'estar en mode
rodeta o algo… però anava malament amb l'eix i m'ha penjat el pc»*, i després de tornar a aparellar: *«en quan emparello tot s'en va a la
merda, em deixa el pc mig penjat»*.

**El culpable era aquest codi i no l'amfitrió.** Des de la 0.190.204 el report s'enviava amb **l'ID del HID al davant** —`[2, botons, x, y,
roda]`, nou bytes al teclat—, i a HID-over-GATT **l'ID no viatja dins del valor**: el porta el descriptor *Report Reference* de cada
característica, i el valor és exactament el que declara el mapa. Qui ho diu és el mateix exemple que aquesta casa va copiar (Zephyr/Nordic:
`Report ID (1)` al mapa i una notificació amb l'`sizeof` de la seva estructura de botons, sense cap byte d'ID), i és la raó per la qual els
modes d'un sol report —que no el posaven— sí que funcionaven.

Amb el byte de més, l'amfitrió llegeix:

| el que envia la placa | el que l'amfitrió hi veu |
|---|---|
| `[2, botons, x, y, roda]` | botons = `2` → **el botó dret premut sempre**; `x` = botons; `y` = `x`; **roda = `y`** |
| `[1, mods, 0, tecla, 0…]` (teclat) | mods = `1` → **Ctrl esquerre premut sempre**; i una tecla més al joc de les sis |

D'aquí surt tot el que es va veure: un punter que només camina d'un eix, una roda que es mou amb el dit, un escriptori amb un botó premut que
no es deixa anar i —al teclat— **dreceres de teclat a dojo amb el Ctrl clavat**, que és el que deixa un PC mig penjat.

**El que s'ha canviat**: el teclat envia vuit bytes (modificadors, reservat i sis tecles), el ratolí quatre (botons, x, y i roda), la lectura
del report contesta les mateixes mides i el report de sortida de les llums llegeix el **primer** byte i no el segon. **I el report de sortida
té la seva referència** (`1, sortida`), que no en tenia cap: una característica `0x2A4D` sense *Report Reference* és una que el perfil no sap
llegir.

**I la lliçó, que val per a qualsevol mapa**: el mapa i el report han de dir el mateix i l'ID només viu al descriptor. Una prova que es podia
haver fet abans de gravar és comptar els bytes: **vuit i quatre**, i si en surten nou i cinc algú ha posat l'ID on no toca.

**`bt dev forget` s'hi queda** (0.191.2) perquè un amfitrió **es guarda el report map que va llegir quan va aparellar** i no el torna a llegir
mai: si mai es torna a canviar el mapa, el vincle vell s'ha de desfer a les dues bandes —la placa amb aquesta comanda i l'altre cap traient
l'aparell de la seva llista—. Amb aquest canvi el mapa no s'ha tocat, o sigui que **el que ja és aparellat no s'ha de tornar a aparellar**.

**I el que es va aprendre pel camí, que val per a qualsevol mapa**: dues característiques d'entrada que diuen el mateix `Report ID` són un
servei que no compleix el HID-over-GATT (per això el mapa porta IDs de debò); la lectura del report ha de tenir **la mida que el mapa
declara** (una mida que no és la de cap report fa que un amfitrió seriós tanqui l'enllaç); i `send_report` **mira el CCCD** abans
d'enviar, perquè una notificació en una característica que l'altre cap no ha encès és una violació del protocol i alguns amfitrions la
contesten tancant.

**I connectat no és escoltat**: el CCCD de cada característica d'entrada és el que decideix si una notificació arriba.
`BLE_GAP_EVENT_SUBSCRIBE` es llegeix i es diu al registre —*«the other side asked for the mouse report»*—, i `IBluetooth::report_enabled()`
(amb `bt::reports_enabled(<paraula>)` i **`bt.ready([<paraula>])`** a Lua) diu si l'altre aparell ja hi sent **un report o l'altre**: la
placa en publica dos i l'altre cap pot haver encès el del teclat i no el del punter. `bt.ready()` sense paraula contesta «algun dels dos»,
que és el que una persona vol saber d'un cop d'ull. L'entremig és el que una persona veu com «connecta però no envia».

**I per què l'enllaç queia tot sol** (0.190.211, l'amo: *«a device is connected» → «the device went away»*, una vegada i una altra, *«No es
realitza la conexio»*). Tres coses, totes tres de protocol:

| Què passava | Per què fa caure un enllaç | Què s'ha fet |
|---|---|---|
| La lectura del report tornava **sempre** la mida del mode compost (9 i 4) | a `keyboard` el mapa en declara vuit i a `mouse` tres; un amfitrió que compara el valor amb el mapa veu una mida que no és la de cap report | `report_access` contesta la mida del mode d'ara |
| `send_report` enviava a **tot arreu**, i `ble_gatts_notify_custom` **no mira el CCCD** | una notificació en una característica que l'altre cap no ha encès és una violació del protocol, i alguns amfitrions la contesten tancant | `send_report` mira `g_report_subscribed`/`g_mouse_subscribed`, que ja es llegien des de la 0.190.208 |
| Canviar de mode deixava el **vincle vell** | l'altre cap va llegir un altre mapa i en reconnectar encreua les claus (MIC) | `device_be` esborra els vincles i **tanca l'enllaç** quan el mode canvia |

I el que faltava per poder-ho veure: **el motiu de la desconnexió**. `BLE_GAP_EVENT_DISCONNECT` porta un codi (`0x08` temps esgotat, `0x13`
l'altre cap l'ha tancat, `0x05`/`0x3D`/`0x3E` autenticació i MIC, `0x16` l'altre cap per un motiu seu) i es llençava; ara surt al registre amb
els paràmetres de la connexió (interval, latència, supervisor) i amb **cada accés** al servei a nivell de feina. I les claus que es
reparteixen porten la identitat (`ENC | ID`), que és el que un telèfon espera d'un teclat de debò.

#### Un ratolí de debò, i el de l'exemple (0.190.259)

L'amo: *«Continuarem amb l'app bthid reanòmena-la a "bt HID". Recorda, la idea es usar el panell com a mouse. Fes que funcioni un dels
dispositius, o el mouse o el teclat. Quan funcioni ja els ajuntarem»*, amb l'exemple `esp_hid_device` de la IDF 5.2.1 a la mà. Tres
coses, i les tres són de protocol i no de gustos:

- **El mapa del ratolí porta la roda, i és el del seu exemple, byte a byte**: `X`, `Y` i `Wheel` amb `Logical Minimum (−127)` i
  `Maximum (127)` i `Report Count (3)`, o sigui **quatre bytes de report** —botons, x, y, roda—, que és el que el seu `send_mouse()`
  envia amb `esp_hidd_dev_input_set(dev, 0, 0, buffer, 4)`. Abans el mapa declarava dos eixos i el report era de tres bytes: legal, i
  és el que aquesta casa tenia, però **el que tothom prova primer és el de tres eixos** i una roda que el mapa no declara és una roda
  que el report no pot portar. El mapa dels dos reports porta la mateixa roda (quatre bytes: botons, x, y i roda).
- **Dues característiques d'entrada que diuen el mateix `Report ID` són un servei que no compleix el HID-over-GATT.** Al mode d'un sol
  report el mapa declara **un** report i cap ID, i les dues característiques (les que el mode compost necessita) contestaven totes dues
  `0, input`: un amfitrió que les llegeix no sap quina és la del mapa i la que triï pot ser la que té la mida de l'altra. Ara la
  segona contesta **`0xFF`**, un ID que el mapa no té, o sigui que **l'amfitrió veu exactament un report d'entrada** i la porta per on
  aquesta placa envia queda una. L'altra manera hauria estat tornar a registrar el servei a cada canvi de mode, i el servei és
  compartit amb la resta de la pila (`ble_gatts_start` és una crida global de NimBLE).
- **I la mida que un amfitrió llegeix és la del mapa d'ara**: `report_access` contesta quatre bytes al mode `mouse` (abans deia vuit a
  la primera característica i tres a la segona, o sigui que el valor que l'amfitrió llegia abans de subscriure-s'hi no era el de cap
  report del mapa).

**I dues línies que diuen on s'atura**, perquè això és el que una persona pot llegir d'aquesta banda sense un analitzador: una quan hi ha
quelcom per enviar i l'altre cap encara no ha escrit el CCCD —*«this board has something to send and the other side has not asked for
the reports yet»*— i una quan el primer report surt de debò —*«the first report went out: 4 bytes on 0x…»*—. Són una vegada per vincle,
no una per fotograma, perquè un ratolí envia un report per cada fotograma del dit (docs/50, docs/95).

#### El canvi de cara i els vincles (0.190.296)

**`bt dev mouse on` reiniciava la placa** (0.190.296, l'amo: *«bt dev mouse on → Guru Meditation Error … LoadProhibited»*, i tot seguit
*«en canvi: bt dev keyboard on … device: on, a keyboard, offered»*). El `LoadProhibited` no era del camí del ratolí sinó de l'esborrat dels
vincles: `ble_store_util_delete_all(<type>, nullptr)` passa a NimBLE una clau **nul·la** i `ble_store_config_find_sec` la desreferencia
(`ble_addr_cmp(&key_sec->peer_addr, BLE_ADDR_ANY)`). **El bucle només s'obre quan la botiga té una entrada**, o sigui que una placa sense
vincles no ho va ensenyar mai i la primera que en tenia —un telèfon aparellat— va reiniciar-se just en el moment de canviar de cara. Ara
s'esborren amb **`ble_store_clear()`**, que és la porta que NimBLE documenta per això, que fa servir una clau a zero i que a més se'n porta
el registre de CCCD.

**I això explica el «connecta però no envia» d'abans**: cada intent d'arreglar-ho canviant de cara reiniciava la placa, i la placa tornava
**amb el vincle de l'altra cara** —un mapa que l'altre cap ja va llegir i no tornarà a llegir—.

**I la 0.190.296 va fer que les dues paraules compressin el mode** (`bt dev keyboard on` no el desava i podia dir «the keyboard is
offered» oferint un ratolí)… **i va durar unes hores**: a la 0.191.0 el mode va desaparèixer i les dues paraules es van fondre en `bt dev
on|off`, o sigui que el problema que aquella simetria arreglava ja no existeix. El que queda d'aquella tarda és el crash, que era de debò.

**I el mode triat amb la ràdio apagada ja no és una pregunta** (0.191.0): no hi ha mode, o sigui que no hi ha res a aplicar en arrencar ni
cap vincle que una arrencada pugui deixar orfe. Aquesta era l'última cosa que la tria tenia a canvi de no servir per a res.

**I `bt status` diu quins reports ha demanat l'altre cap** (0.190.295, i més fi des de la 0.191.0): la línia del dispositiu deia *«and a
device is connected»* i prou, o sigui que un enllaç on l'altre cap encara no havia escrit el CCCD es veia igual que un que ja rebia —que és
exactament el «connecta però no envia» que la pàgina ja sabia dir i el prompt no—. Ara diu *«…and it asked for both reports»*, *«…and it
asked for the mouse report»*, *«…and it asked for the keyboard report»* o *«…and it has not asked for the reports yet»*, i és el mateix
número que una pàgina llegeix amb `bt.ready(<paraula>)`.

**I l'app és un punter** (`apps/bthid`, títol *btHID Mouse*, 0.4.0): o sigui que la pàgina d'espera té **un sol botó** (el commutador
del ràdio, que no s'encén sol) i la vista viva és el pad: el dit que camina mou el cursor de l'altre aparell i el toc que no camina és un
clic. **Ja no tria res** (0.191.0): encén la ràdio i prou, perquè la placa publica el teclat i el ratolí sempre; el que s'ha deixat la
persona és la vista (la sessió `state`).

**I el ratolí té els seus tres botons** (0.190.267, i la icona del teclat amb la insígnia a la 0.190.268, l'amo: *«afegeix 2 o 3 botons a l'app “btHID Mouse” a la part de dalt del panell que fa
de mouse, sota la barra de sistema per fer de botons del mouse»*): a la vista viva hi ha una fila de tres caixes —`Left`, `Middle` i
`Right`— a dalt de tot, sota la barra del sistema, i **el pad del punter comença sota la fila**. Un botó que el dit prem és un `bt.click`
de la seva paraula i **el pad no el veu**, perquè el rectangle que el dit camina (`pad_rect`) no arriba a la fila; un clic que no surt es
diu a la línia i al registre, i un que surt no diu res —un ratolí que escriu al registre cada clic és un registre que no es pot llegir.

**I el moviment també parla quan no viatja** (0.190.295, l'amo: *«connecta, pero no sembla enviar les senyals del mouse, ni els botons :-(»*):
`bt.move` torna fals quan l'altre cap encara no ha encès el report del ratolí, i la pàgina llençava aquesta resposta —o sigui que callava
just quan calia una frase—. El primer moviment que no viatja d'un vincle deixa la seva línia («the other device has not switched the reports
on yet», o «the movement does not travel: the other side is not taking the pointer») i prou: un dit que es mou és un report cada fotograma, i
una frase per fotograma és un registre que no es pot llegir. **El camí del ratolí no s'hi va tocar**: el que hi havia era una pàgina muda,
no un report perdut. I des de la 0.191.0 la pregunta és pel report del ratolí i no pel «algun» (`bt.ready('mouse')`), que era una pàgina
que es creia punter amb la porta del teclat oberta.

#### El teclat, i la caixa que ha d'estar a dalt (0.190.267)

L'amo va demanar la versió teclat —*«Ara fes la versió teclat de l'app “btHID Keyboard”, revisa els requisits
https://novelbits.io/bluetooth-hid-device-design-example-project/»*— i va assenyalar-ne la dificultat abans que hi caiguéssim: *«Hauràs de
posar un TextBox sota la barra de sistema a dalt de tot... Si no hi ha focus, el teclat per software no surt ni es manté»*.

**I tenia raó, i és del sistema i no de l'app**:

- **La banda del teclat segueix el focus** (docs/30, docs/90): surt quan una caixa que pren tecles el té i marxa quan el focus se'n va. Una
  caixa **no enfocada** és una pàgina on el teclat no surt, i una pàgina que només espera que el dit trobi la caixa és una pàgina morta en
  una placa que no té tecles físiques. El que fa `apps/btkbd` en entrar a la vista viva és donar-li el focus i aixecar la banda ella
  mateixa (`kb.target = box` i `kb:show('alpha')`), i `on_resize` la torna a col·locar quan la banda apareix o marxa.
- **La banda ocupa els 256 px de baix**: una caixa allà seria una caixa tapada pel teclat que ella mateixa fa sortir. Per això va **a dalt
  de la vista, a tocar de la barra del sistema**, i el que queda al mig és el que diu què està passant.

**El que hi ha a la pàgina** (`apps/btkbd`, 0.1.1): la caixa a dalt, la línia d'estat i la nota; la banda la posa el sistema. El que
s'escriu marxa **lletra per lletra** amb el `bt.type` que ja existia, i el que compta és la diferència amb el que ja ha sortit —el que
s'ha esborrat són retrocessos i el que s'ha afegit són les tecles, en aquest ordre—, o sigui que una lletra escrita al mig és un retrocés
i la cua tornada a escriure, que és el que fa un teclat de debò. **El retorn de carro de la banda viatja com a Enter i no es queda dins la
caixa**: una caixa d'una línia amb un salt a dins no és el que una persona ha escrit.

**Els requisits de l'article, un per un** (novelbits, *Bluetooth HID Device Design*) i què en fa aquesta banda: el servei `0x1812` amb
*HID Information*, *Control Point*, *Report Map*, *Protocol Mode* i l'*Input Report* amb el seu CCC i el *Report Reference* ja hi eren des
de la 0.190.204 (docs/50); **el que l'article recorda i aquí es compleix** és que el report ha de cabre en el que el mapa declara —el
teclat són vuit bytes i les tecles que en surten no en són mai més de sis alhora, amb els modificadors al primer octet— i que el que
arriba de l'amfitrió (el *Control Point* i el *Protocol Mode*) es llegeix i no s'ignora.

**I el que queda dit a les dues pàgines, perquè no enganyi** (0.191.0): les dues apps **comparteixen el vincle**, perquè el mapa és un de
sol —el teclat i el ratolí amb els seus IDs— i no depèn de quina app hi hagi al davant. Passar d'una a l'altra **no demana tornar a
aparellar**; aquesta frase deia el contrari fins a la 0.190.296 i és el motiu pel qual la tria va desaparèixer.
**I la icona és el que l'app fa** (0.190.265, i refeta a la 0.190.268, l'amo: *«canvía el logo, ara es el logo de bluetooth, posa un mouse
amb logo bluetooth millor»* i després *«L'icona del mouse tampoc te garie detall.. curra't-ho»*): el cos d'un ratolí amb els dos botons en
el to clar i el cos en l'ombra, la ratlla que els separa i la roda amb les seves crestes, i **el logo de Bluetooth en una insígnia** a la
cantonada —disc de paper, anella de tinta i la runa de sempre, que és el mateix gest que el disc del `About`.

**Les dues icones segueixen la paleta de casa i no un catàleg** (0.190.268): paper 255, cos 221, ombra 187, detall 170 i tinta 68 —els
valors que surten de comptar els vint-i-vuit dibuixos de `tools/icons/`—, contorn de setze píxels i cantonades de quaranta-quatre. El
primer intent, amb els dibuixos de Lucide tal com venen, era de línia fina i blanca i no era d'aquest joc (docs/45).

#### Un controlador que ja era encès (0.190.263)

De la placa de l'amo, en obrir *bt HID* i prémer el commutador:

```
[I][APP] bt hid: bringing the radio up
[I][NVS] cfg/bt = on
E (83461) BLE_INIT: controller init failed
[W][BT] the radio did not come up (259): the keyboard and the mouse have nothing to use
```

**259 és `ESP_ERR_INVALID_STATE`** i diu exactament una cosa: `esp_bt_controller_init()` ha trobat el controlador **ja inicialitzat**. És
la mateixa lliçó que el wifi de la 0.190.221 —el que s'inicialitza una vegada no s'inicialitza dues—, però aquí el que el deixava encès
no era el nostre codi:

- **Un `nimble_port_deinit()` que falla a mig camí**: `esp_nimble_deinit()` torna abans d'hora quan `esp_nimble_hci_deinit()` diu que no, i
  llavors `esp_bt_controller_disable`/`deinit` **no s'arriben a fer mai**. El controlador es queda encès per a la resta de l'arrencada i
  cada intent següent rep el mateix 259.

I hi havia una segona cosa, pitjor perquè era invisible: **`g_the_stack_is_up` no es desfeia** a `keyboard_stop()` ni a `host_off()`. Després
de baixar la pila, el següent `bt on` es pensava que ja hi era, es saltava `nimble_port_init` i anava a registrar serveis en un amfitrió mort.

El que fa ara [`the_stack_up`](../../lib/hal_esp32/src/bluetooth.cpp):

1. **La marca baixa amb la pila** als dos llocs que la desfan.
2. **Es pregunta l'estat abans d'inicialitzar** (`esp_bt_controller_get_status()`). Si no és `IDLE` **no és de ningú** → es desfà aquí
   (`disable` + `deinit`) i la ràdio es torna a provar. La línia del registre diu l'estat que hi havia i què se n'ha fet, o sigui que un 259
   no torna a arribar sense explicació. *(La 1.0.13 va treure el mesh, que era l'única cosa que podia deixar el controlador enlaire sense ser
   nostre: aquesta branca era el refús amb què es comptava, i ara no hi ha ningú més a qui preguntar.)*

#### El `-1` era el host sense memòria, i la paraula era d'un teclat (0.190.264)

La segona placa, amb el remei del controlador ja a dins, va arribar **més enllà i va fallar al pas següent** —que és exactament el que havia
de fer si el primer forat era el de debò—:

```
I (32181) BLE_INIT: BT controller compile version [59725b5]
I (32182) BLE_INIT: Bluetooth MAC: 30:ed:a0:ad:0a:fe
E (32214) BLE_INIT: hci inits failed
E (32215) BLE_INIT: nimble host init failed
[W][BT] the radio did not come up (-1): the keyboard has nothing to use
```

I l'amo, llegint-lo: *«“the keyboard” potser estem confonent-nos?»*. Sí: la porta es diu `keyboard_start` des que tot això era un teclat i el
missatge sortia d'aquell nom, en una placa que és un ratolí.

- **`-1` no és cap codi d'error**: és el que `nimble_port_init` contesta sempre que el host falla (`return ESP_FAIL` escrit a mà dins d'IDF),
  o sigui que amaga el motiu. Dins seu, el primer que fa el host és `os_msys_buf_alloc`, i **aquesta sí que torna `ESP_FAIL` quan un
  `calloc` no cap**: el host no podia prendre els seus blocs de treball (12 × 256 + 24 × 320, més les cues d'esdeveniments, d'ordres i
  d'ACL) en la RAM interna, perquè el controlador de la ràdio ja se n'havia menjat uns trenta kilobytes.
- **El remei**: `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL=y`, que fa que `bt_osi_mem_calloc` demani `MALLOC_CAP_SPIRAM`. Va a les dues
  bandes que tenen ràdio **i** PSRAM (`lilygo-t5s3-idf` i `m5-paper-idf`, al `sdkconfig` i al `sdkconfig.defaults`); l'ATOM i el devkit, que
  no en tenen, es queden com eren. **El controlador no s'hi mou** —la seva memòria ha de ser interna—, i el que s'hi mou és el host: uns
  vint kilobytes que així no depenen de quants en quedin lliures quan una app encén el Bluetooth.
- **I el registre diu el que abans no deia**: la memòria interna lliure i el bloc més gran en el moment de pujar la pila, i una segona
  línia quan el codi és `ESP_FAIL` que nomena les dues causes possibles —els blocs del host, o un callback de HCI ja pres—.
- **La paraula, arreglada**: la frase surt d'`g_device_mode` —`the mouse`, `the keyboard`, `the keyboard and the mouse`— i l'èxit diu
  `the device is up as "lunokOS-XXYY" (the mouse)`.

**Provat**: `lilygo-t5s3-idf` i `m5-paper-idf` compilen amb el canvi de `sdkconfig` (recompilació sencera de la IDF a totes dues, perquè el
`sdkconfig` no és un fitxer de codi), i `emulator` segueix compilant. **El que no es pot provar sense la placa és que el ratolí aparegui al
mòbil**: el que hauria de sortir al registre ara és `the radio is up for the mouse: N B of internal memory before, M B after`.

#### La ràdio del wifi té commutador (0.190.221)

L'amo: *«Si pico l'icona de bluetooth es veu al log: `[I][NVS] cfg/bt = on`. Pero a la de wifi no ho he vist cap reacció. Es ben senzill... igual
que el cfg/bt cfg/wifi on/off. Si actives la wifi (passes a "on") està apagada en aquell moment, s'inicialitza»*. I tenia raó que no hi havia
reacció: la clau del wifi cridava `net::connect_stored`, o sigui que **intentava una connexió**, i en una placa que no té cap xarxa desada
contestava amb un avís d'una connexió que ningú no havia demanat.

- **`cfg/wifi`, una paraula a la botiga com `cfg/bt`**: `cfg wifi on|off` al prompt i la clau de la targeta fan el mateix, i el que es llegeix
  després és **el resultat i no el desig** —una ràdio que no arrenca desfà la tria i ho diu.
- **I per fer-ho calia separar el driver de la ràdio**, que aquesta banda tenia en un sol `espWifiReady()`: `esp_netif_init`, el bucle
  d'esdeveniments, les dues interfícies i `esp_wifi_init` **no es poden fer dues vegades** (la segona contesta `ESP_ERR_INVALID_STATE`), i el
  que s'encén i s'apaga és `esp_wifi_start`/`esp_wifi_stop`, que sí que es poden fer tantes vegades com calgui. `wifi_driver_up` fa el primer
  (una vegada) i `wifi_radio_up`/`wifi_radio_off` el segon; el nom vell `espWifiReady` es queda com a àlies del segon, perquè tots els camins
  que ja hi havia volien dir exactament això.
- **Encendre la ràdio la instal·la si cal**: això és el que demanava l'amo amb «si passes a on i està apagada en aquell moment, s'inicialitza».
  Apagar-la deixa anar el que hi hagués (`esp_wifi_disconnect`) i atura el driver **sense desinstal·lar-lo**, o sigui que tornar-la a encendre
  no torna a pagar el driver.
- **La paraula desada es compleix a l'arrencada**: `kernel::net::boot` mira `cfg::wifi_on()` i encén la ràdio, com fa el teclat de Bluetooth des
  de la 0.190.180; si no arrenca, el commutador torna a apagar-se i el registre diu per què.
- **I el que no vol dir encesa, tampoc**: aquest sistema usa la xarxa i la deixa anar quan la feina s'acaba (`net::poll` tanca la ràdio
  **tres segons** després de l'última contestació, des de la 0.197.0 —docs/75—). El commutador diu «la ràdio pot treballar», i per això la clau
  no s'apaga tota sola quan una tasca acaba: el que fa la feina és `wifi connect`/`http get`/`ntp`, i el commutador és la porta de la persona
  (docs/30, docs/75).
- **I la ràdio que la persona ha encès no la tanca el nucli**: amb el commutador cert, una feina fa la seva i la finestra de tres segons no
  s'obre; l'apagada és cosa de qui la va encendre.
- **Quan l'associació falla, el HAL diu per què**: `INet::wifi_last_reason()` torna el codi de la IDF (`WIFI_REASON_AUTH_FAIL` 15, 201
  `NO_AP_FOUND`, 204 `HANDSHAKE_TIMEOUT`…). El nucli el fa servir per no reintentar el que ja se sap que tornarà igual: una contrasenya dolenta
  no es reintenta tres cops, i una xarxa que no es veu sí (docs/30, docs/75).
- **I quan el que falta és el lloc, el HAL ho diu** (0.200.70): `INet::last_refusal_was_memory()` i `IBluetooth::last_refusal_was_memory()`
  separen una placa que no té memòria per a la ràdio d'una ràdio espatllada —des de fora les dues diuen el mateix—, perquè el que s'hi ha de
  fer és el contrari: la primera vol un reinici amb el muntanyís buit i un altre intent, i la segona no. El wifi té el codi exacte
  (`ESP_ERR_NO_MEM` d'`esp_wifi_init`); el Bluetooth l'endevina pel bloc més gran que hi havia abans de demanar la pila de NimBLE
  (`kRadioNeedsBytes`, 29 544 B). **Des de la 0.200.72 aquest número és el que la placa ha après** (`bt/need`, escrit pel delta de
  memòria interna de la primera arrencada bona) i el 29 544 B és només la reserva del primer cop, que és l'única cosa que es pot dir
  abans que aquesta placa hagi tingut mai la ràdio enlaire. El que el nucli fa amb aquesta resposta és a docs/75.
- **On és**: `INet::wifi_radio_on/off/is_on` a `hal/hal.h` (amb definició per defecte, com la resta del HAL), `wifi_driver_up` i
  `wifi_radio_up` a `hal_esp32/src/net.cpp`, l'emulador a `hal_emulator`, `kernel::net::radio_on/off/is_on`, `cfg::wifi_on`/`set_wifi_on` i la
  clau `WiFi` de la targeta del panell.

#### El que s'hi ha anat afegint (0.190.189 → 0.190.191)

- **El nom d'aquesta placa porta l'adreça** (0.190.197): `lunokOS-A1B2` amb els dos últims bytes de la MAC del ràdio (`ESP_MAC_BT` de
  l'eFuse, que es pot llegir abans que la pila sincronitzi), i `lunokA1B2` si el nom no cabés a la resposta de l'escaneig. Un nom igual a
  totes les plaques és una llista de teclats que ningú no distingeix.
- **I els vincles es desen de debò** (0.190.197): `CONFIG_BT_NIMBLE_NVS_PERSIST` no hi era, o sigui que la botiga del ràdio vivia a la RAM.
  El símptoma no era cap error sinó dues coses que no funcionaven mai: el teclat d'un mòbil s'havia de tornar a aparellar a cada reinici, i el
  `bt host reconnect` no podia trobar res. Ara els vincles van a la partició NVS que el sistema ja té per als ajustos.
- **Els noms de la llista** (0.190.189). El nom d'un aparell no cap als trenta-un bytes de l'anunci: qui el porta és la **resposta de
  l'escaneig**, que arriba com un segon event de la mateixa adreça. La fila s'actualitza en lloc de descartar-se, i l'exploració és
  activa i sense filtre de duplicats. **Va ser un error meu** i l'amo el va veure des de la placa: *«0 (no name) 68:13:85:87:EE:3B other
  … No hi han noms ?»*.
- **`bt scan [segons]`** (0.190.191): tres segons de sèrie i fins a seixanta, perquè un aparell que dorm no es veu en tres segons.
- **I la llista diu què és cada aparell** (0.190.196, l'amo: *«No em crec que no pesqui ni un sol nom! ni identificar el tipus, ni cap info
  adicional (senyal batería… no sé alguna dada mes)»*). El que es llegia de l'anunci era el nom i prou; ara també se'n treuen tres coses que
  hi són i que es llençaven: el **senyal** (`disc->rssi`, en dBm), l'**aparença** (`0x19` del registre del Bluetooth: telèfon, ordinador,
  teclat, ratolí, televisió…) i el **primer servei de setze bits** que anuncia (`0x1812` és un HID, `0x110B` un aparell d'àudio). El tipus
  és l'aparença, i si no n'hi ha el servei; i quan les taules no el saben, la línia de sota diu els números en lloc d'inventar-se'n un nom.
  **El que no es pot tenir a l'scan, i es diu**: el nom d'un aparell que no l'anuncia només es pot llegir **connectant** (GAP Device Name,
  `0x2A00`), i la bateria igual (`0x180F`); són les dues feines que queden en aquesta llista.
- **Tornar-hi sol** (0.190.191): els vincles viuen a la botiga del ràdio, o sigui que `host_reconnect` pregunta
  `ble_store_util_bonded_peers` i llança el link a l'arrencada, **sense esperar** —el boot no ha de costar mig segon de prompt.
- **I si no hi ha res a què tornar, el ràdio no s'encén per preguntar-ho** (0.190.203). El camí de la botiga buida sortia deixant
  `g_host_wanted` a cert i la pila encesa, i això es veia a la Paper a cada arrencada: `bt` deia `host: on` sense que ningú ho hagués
  demanat, i el controlador —i el PHY amb ell— corria per a un vincle que no existia. La primera arrencada d'una placa que mai no ha
  aparellat res s'ho emportava tot, i el registre ho diu amb dues línies que no semblen del mateix assumpte: `W (861) esp_psram: … 4MB
  is mapped` i, dos segons i mig més tard, `W (5480) phy_init: failed to load RF calibration data (0x1102), falling back to full
  calibration` —la partició `phy_init` era buida perquè en aquest build el ràdio no havia corregut mai, i la calibració sencera del PHY
  és el que hi havia entremig—.
- **I el remei no és baixar la pila allà mateix, i això es va aprendre amb un pànic**: la primera versió d'aquest arreglament cridava
  `host_off` tot just després d'haver pujat la pila, i la placa va contestar `Guru Meditation Error … LoadProhibited` amb la traça a
  `ble_hs_event_start_stage2 → ble_hs_start → ble_hs_sync → npl_freertos_callout_is_active` i `EXCVADDR 0x0`, anunciat cada dos segons
  amb `NimBLE: Host not enabled. Dropping the packet!`. **Un `nimble_port_deinit()` just després de `nimble_port_freertos_init()` deixa
  la tasca del host corrent amb les seves estructures ja alliberades.** Desfer-se de la pila només és segur quan la pila ha acabat de
  néixer, i el lloc on es fa és el `bt off` del prompt.
- **La resposta bona és no encendre-la**: una marca d'un byte a la NVS (`bt/paired`, escrita al `ENC_CHANGE` sense error i esborrada a
  `bt host forget`) contesta `host_remembers()` sense obrir la pila, i l'arrencada només reconnecta si diu que sí. Una placa verge no
  toca el ràdio i no paga la calibració del PHY per res; el `bt host reconnect` del prompt passa per sobre de la marca, perquè allà ho
  ha demanat una persona. La marca diu la veritat en els dos sentits: si diu que sí i la botiga és buida —l'altre cap ens ha
  oblidat—, la marca s'esborra i el que queda és el que hi ha (docs/50, docs/60, docs/70).
- **Els llums del teclat virtual** (0.190.191): el **report de sortida** del HID és el que el mòbil escriu per encendre el Caps Lock, i
  ara es llegeix (l'`0x2A32` del boot i una característica **Report** `0x2A4D` de sortida per a qui parla el protocol de report) i es diu
  al registre i a `bt`. La placa no té teclat físic: saber-ho és l'única cosa que en pot fer.
- **El ratolí** (0.190.191): el mateix servei `0x1812` amb un report de **tres o quatre bytes** en lloc de vuit. Es distingeix per la
  **mida** i es compta —on és i quins botons té, a `bt`—, i el clic va al registre quan canvia (un moviment no: un ratolí en fa desenes
  per segon). **El cursor a la pàgina no hi és**: això és una feina de la UI i no d'aquest fitxer, i fer-la a mitges seria un ratolí que
  mou un punter invisible.
- **El que encara no hi és, i es diu**: la **bateria** del teclat (`0x180F`/`0x2A19`) vol una segona descoberta de serveis dins la
  cadena de callbacks que fa que el teclat funcioni, i no s'ha volgut embolicar aquesta cadena per una dada de guarniment.
- **I el que costa, fila a fila** (0.190.199, l'amo: *«la comanda stats s'està quedant enrere… no trobo el bluetooth i segur que hi han
  molts més que falten, calen sondes per tot arreu»*). El ràdio i obrir una app eren les dues úniques feines que no tenien fila a `stats`,
  i ara en tenen cinc: **`radio.up`** (encendre la pila, per la porta del dispositiu o la de l'amfitrió: el preu és el mateix i és el que
  decideix si el ràdio cap en una placa sense PSRAM), **`radio.scan`**, **`radio.pair`** (lligar-se o tornar a un de conegut), **`radio.tap`**
  (una tecla, amb l'espera de prémer i deixar anar a dins) i **`app.start`** (l'intèrpret i el primer torn, al voltant de `luabind::start`).
  Cap d'elles no és dins el HAL: **el HAL no mesura res** —les sondes les posa el nucli al voltant de les crides—, que és la mateixa regla
  que fa que un conductor no sàpiga que el `stats` existeix (docs/75).
- **`keys_arrived` no es mesura, i s'ha de dir per què**: les tecles que arriben de l'aire es tracten al **fil de NimBLE** i no al torn, i
  el metre no té pany. Una escriptura des d'allà es barallaria amb el `stats` del nucli, i un comptador que es trenca és pitjor que un de
  fosc: el que es compta és el **torn que la tecla desvetlla**, que ja és a `kernel.loop` i a `queue.wait`.

## L'A2DP: la ràdio que envia so (0.200.75)

L'amo: *«en aquest usarem bluedroid enlloc de nimble, usarem A2DP per enviar tons a un altaveu bluetooth»*. És la primera ràdio
d'aquest projecte que **no és un teclat ni una xarxa**, i el que canvia no és una opció: és la pila sencera.

### Per què una banda nova i no una opció de l'ATOM

- **NimBLE no té Classic en aquesta IDF.** L'A2DP és un perfil del **Classic Bluetooth**, i el host que el porta és Bluedroid
  (`esp_a2d_source_*`). El `BT_CLASSIC_ENABLED` de la Kconfig depèn de `BT_BLUEDROID_ENABLED` i d'`IDF_TARGET_ESP32`, i prou: al
  S3 no existeix. O sigui que un build no pot tenir el teclat de NimBLE i l'A2DP alhora, i per això el mateix xip té **dues
  bandes**: `m5-atom-lite-idf` (NimBLE, la de sempre) i `m5-atom-lite-bluedroid-idf` (aquesta) (docs/80).
- **El controlador va en mode doble (BTDM)** encara que aquí no s'usi el BLE: el `wifi_provisioning` de la IDF té una part BLE
  que crida `esp_ble_gatts_*`, i aquests símbols només existeixen si el *host* compila la meitat BLE —amb el host a mitges
  l'enllaç falla amb mitja dotzena de `undefined reference`, comprovat compilant—. Amb el host sencer i el controlador a mitges
  la pila no queda en la combinació que el fabricant suporta: el que es paga és **un** enllaç BLE (`BTDM_CTRL_BLE_MAX_CONN=1`) i
  el que s'estalvia és una arrencada que ningú ha pogut provar.
- **El que costa**: 33,0 % de RAM estàtica i 93,3 % de flash de la ranura de 2,5 MB, contra 28,3 % i 86,9 % de la banda de
  NimBLE. Els números i el que queda lliure són a docs/75.

### El que fa el driver, i el que no

| Peça | On viu | Per què |
|---|---|---|
| La pila (controlador → Bluedroid → GAP → A2DP) | `lib/hal_esp32/src/a2dp.cpp` | És del xip i no de la placa: el mateix codi serviria qualsevol ESP32 amb Classic |
| El generador del to | el mateix fitxer, dins el callback d'ompliment | La pila el crida **des de la seva tasca** quan vol més mostres, i entrar a l'intèrpret des d'allà seria demanar-li al torn una cosa que la tasca de la ràdio no pot esperar (docs/30) |
| El repòs quan l'app que el va fer sonar ja no hi és | `lib/kernel/src/a2dp.cpp` (`poll`) | Una ràdio que envia xiu-xius a un saló buit és pitjor que una ràdio encesa, i una app que mor no pot callar-se sola |
| Els mots del prompt (`bt` en mode source) | `lib/kernel/src/shell.cpp` | És la mateixa comanda que el teclat de l'ATOM, amb un altre costat |

### Tres coses que es van aprendre de la font del fabricant

- **El nom d'un aparell no arriba com a propietat.** En aquesta pila el resultat d'una exploració porta **tres** propietats —la
  classe, el senyal i l'EIR— i la del nom (`ESP_BT_GAP_DEV_PROP_BDNAME`) no la posa mai (`btc_gap_bt.c`, `BTA_DM_INQ_RES_EVT`).
  O sigui que mirar-la seria una branca que no s'executa mai.
- **I l'EIR no és una cadena**: és una llista d'articles `[llarg][tipus][dades]`, i el nom és l'article de tipus **0x09** (sencer)
  o **0x08** (curt). Copiar el bloc sencer dona un nom que comença per un byte de llargada —i és el que es veuria a la llista—, o
  sigui que es camina article a article, com diu el *Supplement to the Bluetooth Core Specification*.
- **L'aparellament és *Just Works***: capacitat d'entrada/sortida cap i PIN variable, que és el que un altaveu pot respondre
  perquè no té teclat on posar-hi un número. Sense dir-ho, la pila demana un aparellament que ningú pot respondre i l'enllaç es
  queda a mig fer.

### L'aixeta del so

1. L'enllaç puja i l'esdeveniment diu `CONNECTED`: el driver **pregunta** si el canal de mitjans és a punt
   (`ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY`) —no el pot obrir a cegues—.
2. La resposta arriba com un `MEDIA_CTRL_ACK`, i llavors sí: `ESP_A2D_MEDIA_CTRL_START`.
3. La pila comença a demanar PCM, i el generador l'omple. **Sense to, el buffer va en silenci i no s'atura el corrent**: un
   enllaç que s'obre i es tanca per cada to és una pila que no acaba de sonar mai.
4. `tone(hz, ms)` compta les mostres que queden; quan arriba a zero el buffer es queda en silenci sol. `tone(hz, 0)` no s'acaba:
   el para `silence()` o el torn del nucli.

**La ona és quadrada**, i no per mandra: una quadrada és un comptador i una comparació —`2^32 · f / 44100` és el pas de la fase
en coma fixa de 32 bits, i el desbordament és la volta de l'ona—, o sigui que no cal cap taula ni coma flotant per fer sonar un
número exacte, i el que se sent és la freqüència. El nivell és **mig recorregut** (8 000 de 32 767) perquè un to a tot el
recorregut retalla al conversor i sona a distorsió.

### El registre de la posició, que és del sistema (1.0.9)

L'amo: *«Les coordenades obtingudes pel GPS s'han de guardar al SD amb l'hora. Això ho ha de fer el sistema no una app. Es passiu, no fa
crides al GPS, quan qualsevol app demana el GPS el sistema aprofita per obtenir la posició i guardar-la junt amb l'hora en un log de text
a l'SD, abans d'enviar-ho a l'app lua»*.

- **On**: a la porta que totes les apps fan servir (`kernel::gps::fix`), **abans** de respondre. El que una app llegeix i el que la
  targeta té no poden discrepar, i no cal cap app ni cap crida nova al receptor: el que s'hi desa és la posició que l'app ha demanat.
- **I amb ningú preguntant** (1.0.12, l'amo: *«Fer que el GPS pugui seguir funcionant en segon plà (el sistema rebent linies nemea i
  guardant-lo a l'SD com et vaig dir que fessis)»*): si el commutador del receptor és encès (`cfg.gps()`, el botó de l'app `gps` i
  `cfg gps on`) el torn del nucli (`kernel::gps::poll`) escriu la línia ell mateix, o sigui que el registre segueix creixent amb la
  pantalla en una altra pàgina o amb cap app oberta. La porta de `fix` no hi fa res de més: la línia duplicada la treu la comparació
  amb l'última desada.
- **Fitxer**: `/sd/logs/gps.log`, una línia per posició i de text pla:
  `1765000000 41.3874000 2.1700500 8` — l'hora en segons d'època (o `-` si la placa no en té), la latitud i la longitud amb set
  decimals, i quants satèl·lits s'han fet servir. Una app ho llegeix amb `fs` i ho converteix amb `time.date`.
- **Sense duplicats**: la mateixa plaça dues vegades és la mateixa plaça, i el registre creix amb el viatge i no amb el rellotge. La
  comparació és amb l'última que s'ha escrit en aquesta encesa, i a l'arrencada es llegeix **l'última línia del fitxer** (noranta-sis
  bytes, no el fitxer sencer) perquè el primer punt d'un reinici no es torni a escriure (docs/50, docs/70).
- **I una posició que no s'ha mogut no és una posició** (1.0.17, l'amo: *«el log del gps no pot tenir entrades repetides, si no s'ha
  mogut la posició no es fa registre, només es grava quan la coordenada canvia»*): la igualtat exacta no n'hi havia prou, perquè el
  receptor té soroll propi i una placa quieta dona un `*_e7` diferent a cada arrodoniment. El que es compara és **la distància**:
  menys de mil·lèsimes de mil·lèsima de grau en les dues coordenades —uns onze metres de nord a sud i uns vuit d'est a oest— és el
  mateix punt i no mereix una línia. El terra és `kMovedE7` a `kernel/src/gps.cpp`.
- **La targeta és la condició**: si no n'hi ha, no es desa res i res no peta; el dia que n'hi hagi, el registre comença.
- **El que encara no té** (i que caldrà quan hi hagi mesos de dades): una mida o una volta del fitxer. Avui creix sense límit.

### Les dues cares del dispositiu i les apps que les encenen (1.0.8)

El mapa de reports d'aquesta placa porta el teclat **i** el ratolí, i el que es pot apagar és el que la placa **escriu** per aquell
costat (`bt.keyboard([on])` i `bt.mouse([on])`, i al prompt `bt dev keyboard|mouse on|off`). L'app **Bluetooth** és la que mana: els
dos commutadors són seus i una persona els deixa com vol.

**I les pàgines que fan servir un costat l'encenen en obrir-se** (l'amo: *«Si l'app s'obre ha d'activar el bt dev keyboard on. La del
mouse HID ha de fer el mateix amb el bt dev mouse on»*): `btkbd` encén el teclat i `bthid` el ratolí, perquè una pàgina que envia
tecles o mou un cursor amb el costat apagat no fa res i no ho diu enlloc —el que es veu és una app que no va—. **I el tornen a
apagar en marxar només si l'han encès elles**: l'aparell que una persona ha configurat a l'app Bluetooth ha de continuar sent el seu.
Quan una finestra d'alarma aparta la pàgina, `on_close` el deixa com estava i el cos de l'app el torna a encendre en tornar (docs/30).

### Com se sap que hi ha dades passant (1.0.2)

El llum de la placa diu el Bluetooth de tres maneres —respir quan no hi ha ningú, blau fix quan hi ha un dispositiu, parpelleig mentre
s'envien dades (docs/30)— i el «mentre s'envien dades» **no és una estimació**: és un comptador.

- **`IA2dp::fed_calls()`** és el número de vegades que la pila ha demanat mostres; l'incrementa el callback d'ompliment del driver, o
  sigui **el mateix lloc que omple el buffer**, i es torna a zero quan el corrent s'obre i quan es tanca. El nucli el llegeix pel servei
  (`kernel::a2dp::fed_calls()`) i el Bluetooth en fa la pregunta que el llum vol (`bt::data_calls()`), sense que el llum sàpiga què és
  l'àudio.
- **És un número d'una paraula i no un pany**, com la resta d'aquest fitxer: la tasca de la pila l'escriu i el torn del nucli el llegeix,
  i el pitjor que pot passar és que un torn vegi el número de fa un microsegon.
- **Les bandes que no tenen A2DP responen zero** (la interfície el té de sèrie), o sigui que el llum es queda amb el respir i el blau fix
  del teclat del BLE i no hi ha cap `#if` al nucli.
- **El que compta és el so i no el teclat**: un teclat que escriu caràcters no fa parpellejar el llum perquè el que l'amo volia veure
  parpellejant és el que s'envia (l'àudio); el teclat connectat sí que fa el blau fix, que és la pregunta `bt::a_peer_is_there()`.

### Dues tasques i cap pany

El que hi ha a `a2dp.cpp` s'escriu des de la tasca de la pila (els callbacks) i es llegeix des del torn del nucli, i tot el que
les dues toquen és **un número d'una paraula** (`l'estat`, els comptadors del to) o una fila que només canvia mentre l'exploració
és en marxa —i una persona llegeix la llista quan ja s'ha aturat—. Un pany aquí seria un pany que la tasca del so hauria d'agafar
per cada mostra, o sigui un bloqueig al camí dels altaveus per protegir un nom.

### La memòria, que en aquesta banda és la que decideix (après a la placa, 6/12)

- **La font de so és el Bluetooth d'aquesta banda**, o sigui que passa pel mateix camí que el teclat de l'ATOM: si
  `esp_bt_controller_init` (o Bluedroid, o la font) torna `ESP_ERR_NO_MEM`, el servei del nucli demana el **reinici en silenci** —el
  cartell `Please wait`, la pàgina desada, una sola oportunitat— i l'arrencada que ve la torna a provar amb el heap buit. El driver
  diu si el que va faltar era memòria amb `last_refusal_was_memory()`, i el commutador de Bluetooth dels ajustos encén la font
  d'aquesta banda i no el teclat (docs/30, docs/75).
- **Dos enllaços ACL i no un** (`CONFIG_BTDM_CTRL_BR_EDR_MAX_ACL_CONN=2`, el valor del fabricant): amb un de sol, un segon intent de
  lligar-s'hi mentre el primer enllaç encara es tancava el rebutjava **el nostre** controlador amb `HCI_ERR_MAX_NUM_OF_CONNECTIONS`
  (0x09), i la pila ho deia com `SDP - Rcvd conn cnf with error: 0x9` i `BTA_AV_OPEN_EVT::FAILED status: 2` (`BTA_AV_FAIL_SDP`).
  1,2 KB de DRAM perquè un reintent no caigui sol.
- **Les dues xifres al registre**: abans de demanar la pila es diu què hi ha (`B free, N in one piece`) i, quan puja, què ha quedat i
  quant n'ha costat. És el número que la propera placa es pregunta abans de provar-ho (docs/75).

### El que aquesta banda no fa

- **No és un receptor** (`sink`): ni el driver ni el `bt` el porten, i un `bt sink` és una negativa amb el motiu.
- **No hi ha AVRCP**, o sigui que la placa no mana el volum de l'altaveu ni li diu què sona; i **no hi ha selector de còdec**:
  el que la pila negocia és SBC, que és l'únic que aquesta IDF porta com a font.
- **No s'ha provat amb un altaveu de debò**: aquesta sessió no té ni la placa ni el port (i el port és de l'amo). El que està
  comprovat és que la banda compila i que la pila s'enllaça sencera; el primer `run speaker` a la placa és el que ho dirà.

### El que la placa ha ensenyat del to (6/12, 0.200.75)

- **El to del prompt no es calla sol**: `bt tone 1000 1000` surt del prompt, on **no hi ha cap pàgina al davant**, i la primera versió
  el callava al torn següent —el to durava zero i el que arribava als cascos era silenci, amb el corrent obert i tot—. El que es
  recorda és si el to el va demanar una **pàgina**; la regla («un to no sobreviu a l'app que el va fer sonar») segueix valent només
  per a ella, i el del prompt el para `bt silence` o el seu propi `ms`.
- **El corrent s'obre amb el primer to i es tanca quan s'ha acabat**: obrir-lo costa el codificador SBC i els seus búfers de TX
  —`osi_malloc(4096+16)` per paquet, i a la placa un enllaç sense cap to va deixar una app sense memòria per arrencar—, o sigui que un
  altaveu enllaçat i en silenci costa l'enllaç i res més.
- **El `STOP` es demana una vegada**: és asíncron i l'estat no canvia fins que la pila contesta, o sigui que demanar-lo a cada torn
  omplia la cua (`un-acked a2dp cmd: 3`) i deixava el `bta_av_str_stopped: audio_open_cnt=1` al registre. I un to que arriba mentre
  s'estava tancant **el torna a obrir**.
- **El que ha viatjat es diu**: en obrir el corrent s'escriuen les dues xifres del heap (`54 328 B free, 49 152 in one piece`) i en
  tancar-lo, **quants bytes de PCM ha xuclat l'encodificador i en quantes crides**. Un to que sona i un corrent que no ha portat ni un
  byte es veuen iguals des de fora —cap so— i volen arreglar-se al revés (docs/75, docs/95).
- **I el nom de l'aparell no es perd en lligar-se per adreça**: `bt connect aa:bb:…` deixava `sink: (no name)` d'un altaveu que
  l'exploració ja havia batejat; ara el nom es busca a la llista.

### La melodia, i per què es toca des del prompt (0.200.79)

**L'app i la font no hi caben alhora en aquest xip, i està mesurat**: la placa té **181,1 KB** de heap; amb la font encesa en queden
**59,0 KB**, i el pic d'un intèrpret de Lua en aquesta banda és de **54,3 KB**. El que queda per al codificador SBC són 4,7 KB quan en
vol uns setze, i el `min free heap` del registre va arribar a **624 B**. No és un problema d'ordre: és que falten uns quinze kilobytes.

Els camins per recuperar-los i per què no s'han pres (encara): el **BLE del host** no es pot treure perquè `protocomm_ble.c` es compila
sempre que hi hagi Bluedroid (`if(CONFIG_BT_BLUEDROID_ENABLED)` a `components/protocomm/CMakeLists.txt`) i sense els seus símbols
l'enllaç falla; els **búfers del codificador** (4 × 4 112 B) els fixa la IDF; i **fer l'intèrpret més barat** vol dir registrar les
taules de l'API a demanda, que és una cirurgia al cor de `luabind` i s'ha de provar a la placa.

**El que sí que hi cap és la melodia com a dada**: `bt play elise` llegeix `/apps/elise/res/tune.txt` —una línia `<nota> <setzens>`, i
les línies que comencen per `#` són comentaris—, en fa passos i els dona al driver, que **els camina dins la tasca del so** (el callback
d'ompliment compta mostres i canvia de nota quan toca, amb el noranta per cent del temps sonant i el deu per cent de forat). O sigui que
el prompt torna de seguida, el to s'atura sol al final, i la mateixa melodia la llegeix l'app `elise` amb `fs.read`: **una sola còpia**
(docs/30, docs/75).

### El volum, que és el de dins i no el de fora (0.200.80)

`a2dp.volume(p)` i `bt volume [0-100]` mouen **l'amplitud de l'ona dins les mostres** —de 0 a 32 000 de 32 767, o sigui que el 100 % es
queda una mica per sota del fons perquè una quadrada a tot el recorregut retalla—, no el botó de l'altaveu: no hi ha AVRCP en aquest
build, i per tant aquesta placa no pot girar el potenciòmetre de l'altre costat del fil (docs/50).

**El número es desa** al magatzem (`bt/vol`) quan el driver l'accepta, i el `boot` del servei el torna a posar a la font quan la troba: és
una decisió de la persona i no un número del driver, com el commutador del Bluetooth. El de sèrie és el **25 %** que abans hi havia
escrit a mà (`8 000`), i el nivell es recalcula a l'instant, o sigui que un `bt volume` amb una melodia a mig fer es nota de seguida.

### Les tres apps que fan servir aquesta API

`speaker` (buscar i lligar), `tones` (fer sonar) i `elise` (una melodia), totes tres de shell i sense pàgina: el que una persona
llegeix és el port (docs/40). **`elise` toca el tema d'inici de *Für Elise*** —Beethoven, 1810, o sigui de domini públic— com aquells
programes de QBasic feien amb un `PLAY` darrere l'altre: **una nota alhora**, amb la mà esquerra intercalada i el tot escrit en
**setzens de 150 ms**, que és el que fa que la melodia soni com la recorda tothom amb un sol to. `-2` la toca dues vegades, `-f` i `-s`
mouen el tempo, i una línia buida o `stop` acaben l'app (l'amo: *«fes una app que toqui Para elisa amb tons»*).

## Una pàgina, amb TLS, sense parar el sistema
`http_get_start` no baixa res: desa l'adreça i aixeca una tasca de **10 240 B** de pila, que és qui fa
la feina. El nucli pregunta `http_poll` a cada torn i dona la resposta com a promesa.

| Qui | Què fa |
|---|---|
| Tasca | `esp_http_client_init` → `open` → `fetch_headers` → llegeix → `close` → publica (o llença, si ningú la vol) |
| Nucli | pregunta l'estat a cada torn, compta el termini, copia el cos i **allibera** |
| Ràdio | es puja perquè la petició porta `needs_network` i es tanca tres segons després de l'última feina (0.197.0, docs/75) |

- **El TLS, prim** (0.197.9, l'amo: *«Treu els protocols antics i llegeix la pàgina per estalviar algo de pila i heap»*): els números
  són **de la documentació de la IDF 5.2.1** (§ *Mbed TLS → Reducing heap usage*, l'exemple `https_request` amb la validació del
  servidor encesa) i no mesures d'aquesta casa: de sèrie **42 196 B**, buffers de mida variable 42 120 B, sense desar el certificat
  de l'altre cap 38 533 B, i **amb buffers dinàmics 22 013 B**. O sigui que el que es guanya són vint kilobytes, i la diferència
  importa perquè `esp-aes` necessita un tros **contigu de RAM interna** per desencriptar cada registre —el `Failed to allocate
  memory` amb què l'app del temps es va quedar sense previsió (0.197.8)—. El que hi ha posat a `sdkconfig.defaults`:
  `CONFIG_MBEDTLS_DYNAMIC_BUFFER`, `DYNAMIC_FREE_CONFIG_DATA`, `DYNAMIC_FREE_CA_CERT` i `SSL_VARIABLE_BUFFER_LENGTH`; el certificat
  de l'altre cap no es desa (`SSL_KEEP_PEER_CERTIFICATE`); i **fora els protocols i les corbes que no es fan servir**: TLS 1.3
  (experimental, només de client i incompatible amb els buffers dinàmics), DTLS, els tiquets de sessió del client, i les corbes de
  Brainpool i les de 192 i 224 bits (docs/50, docs/75).
- **TLS**: `esp_crt_bundle_attach`, el paquet d'autoritats del build
  (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y`). No hi ha cap certificat escrit al repositori i no hi ha
  manera de desactivar la verificació.
- **Els errors es diuen pel seu nom**: el que és `>= 0x8000` ve de la pila de TLS; els quatre codis que
  són del sòcol i no del certificat (`CANNOT_RESOLVE_HOSTNAME`, `CANNOT_CREATE_SOCKET`,
  `FAILED_CONNECT_TO_HOST`, `CONNECTION_TIMEOUT`) es queden a `kConnect`. La resta és `kTls`, i el nucli
  en fa `E_TLS` en comptes de fer creure que el servidor no hi era.
- **Una pàgina que no cap es refusa, no es talla**: en arribar al sostre es llegeix **un byte més**; si
  el servidor encara en té, l'error és `kTooBig`.
- **Si ningú la vol** (`http_release` amb la feina a mitges, o `wifi stop`), la tasca allibera ella
  mateixa el que havia demanat.
- **`HttpResult` no porta capçaleres**: no les ha demanades ningú i una llista costa memòria (docs/75).

## Energia: son i velocitat

- **Dues fondàries.** `kLight` conserva la memòria, l'intèrpret i la consola i el sistema segueix on era;
  `kDeep` només conserva el que hi ha a la memòria del RTC i la placa **s'arrenca de nou**, i el que hi
  havia corrent torna del registre de sessió (docs/30).
- **Es desperta pel temporitzador del RTC i pel botó.** El rellotge de paret sobreviu al son profund
  perquè l'IDF el desa a la memòria del RTC i nosaltres hi guardem la marca (`RTC_DATA_ATTR`), i
  l'`esp_timer_get_time` segueix comptant, o sigui que en tornar el sistema sap quant s'ha desviat.
- **El RTC d'aquest xip és l'oscil·lador RC intern** (no hi ha cristall de 32 kHz a la placa): el drift
  és real i és un número que s'ha de mesurar (docs/90).
- **El port sèrie no el desperta.** `esp_sleep_enable_uart_wakeup` existeix, però un caràcter que arribi
  mentre dorm es perd; i per això una placa **sense xip de rellotge no s'adorm sola**: una placa sense
  pantalla que s'adorm quan ningú escriu es menjaria les tecles de la persona. Al Paper sí que ho fa,
  i només quan hi ha una alarma pendent (docs/60).
- **La línia s'ha buidat abans de parar el rellotge.** Un `write()` de la consola torna quan el byte és
  al buffer del port, no quan ha sortit pel fil, i els dos sons aturen la UART: sense esperar, l'última
  línia que llegeix una persona arriba **tallada a mitges**. El nucli ho demana a la consola
  (`IConsole::flush()`) just abans de cridar el `sleep` de la placa, sigui quin sigui el so; a l'ESP32
  això és el `flush` del PAL, que espera que la FIFO i el registre de desplaçament de la UART quedin
  buits (amb un sostre de cent mil·lisegons, 0.190.69). És al nucli i no a cada placa perquè la consola
  és del sistema i no del xip.
- **El processador arrenca a 160 MHz** i es pot dur a **240 o a 80**, mai per sota: el rellotge el mou
  `esp_pm` des de la 0.190.175 —que manté l'APB i el tick en pas— i per sota de 80 l'APB baixa i cap perifèric es
  reconfigura —ni el port sèrie, que és l'única interfície d'aquesta placa. Un valor que no sigui un dels
  passos es refusa, no s'arrodoneix.
- **I la línia s'ha buidat també abans de moure el processador** (0.179.43): la velocitat del port sèrie
  surt del rellotge del bus, i el xip la torna a calcular quan canvia la freqüència. Els bytes que ja són
  a la FIFO i al registre de desplaçament surten a la velocitat de abans i el port els ensenya com a
  **escombraries**, o sigui que la corrupció cau a l'**última línia escrita abans del canvi** i no a la que
  ve després. Es va veure al registre de la placa: `[D][PANEL] paint 60,356 72x76 … (page 108lx␘␂����2,
  76 rows of 36 B)` amb `[I][POWER] cpu 160 MHz from 240` a la línia següent. `move_to` i `set_cpu_mhz`
  buiden la consola (`IConsole::flush()`) abans de cridar la placa, pel mateix motiu que el son.
- **I la consola no penja de l'APB** (0.190.177, vist a l'ATOM el 21/11: `lunok> [I][P��f␙�X] cpu 80 to␀␘L␓␘…`): la UART de l'ESP32 treu
  el baud del seu rellotge font, i `UART_SCLK_DEFAULT` és l'**APB** — el mateix que el DFS mou. El PAL la declara amb **REF_TICK**
  (1 MHz, que la IDF manté quan l'APB canvia) a l'ESP32 i amb el **cristall** a l'S3; 115 200 sobre 1 MHz és un divisor de 8,68 que el
  perifèric accepta amb la part fraccionària (docs/60).
- **I sí que hi ha DFS des de la 0.190.175** (abans aquesta línia deia el contrari): `CONFIG_PM_ENABLE` és a les vuit bandes i el
  rellotge el mou `esp_pm` entre un **terra** i un **sostre** que li diu `power::apply_the_range`. El xip manté el tick, l'APB i els
  PLLs en pas quan canvia, i els drivers de **SPI master, I2C, I2S i SDMMC agafen el seu lock d'APB** durant la transacció, o sigui
  que el vidre, el tàctil, el panell de la T5S3 i la targeta no noten el canvi. **I el son lleuger automàtic, des de la 0.190.178,
  també hi és** —la 0.190.175 el va deixar apagat a propòsit i aquesta línia deia que el tickless tindria la seva idea de quietud:
  el que faltava no era la idea sinó **la pregunta**. La gestió de potència crida `the_doors_are_shut()` abans de cada son, i aquest
  pany només és obert mentre el torn del nucli espera a la cua amb les portes de la placa armades (`open_the_nap_doors`, docs/60).
- **I el terra i el sostre es poden limitar** (0.189.107 i 0.190.175, l'amo: *«[X] Frequency scaling allowed: [X] 80Mhz
  [X] 160Mhz [X] 240Mhz»*, i després *«el toggle del mig, fora»*): `Allow 80 MHz` i `Allow 240 MHz` són els dos únics ajustos i
  són el `min_freq_mhz` i el `max_freq_mhz` que rep el xip —`cfg freq 240 off` baixa el sostre a 80 i `cfg freq all` els torna—
  i **el sostre val per a tothom**, també per a una feina que demana el cim per pintar, perquè un ajust que només és una
  suggerència no és un ajust. **El 160 no és cap ajust**: `cfg::set_freq_allowed(160, …)` respon que no, perquè el DFS pot passar
  per qualsevol freqüència entre el terra i el sostre i una que no es pot permetre ni prohibir no ha de ser un toggle (docs/30,
  docs/60).
- **I un dit al vidre vol el cim** (0.190.87, l'amo: *«Si el dit està tocant la pantalla i hi ha cpu scaling => 240mhz»*).
  Mentre hi ha un contacte, `power::note_a_finger` agafa el lock del sostre —el lleva el dit i no un rellotge— i el xip no té res a
  decidir: la càrrega d'un dit quiet és la d'una placa avorrida, i el que aquell dit espera és la resposta d'un control. **Passa pel
  mateix `hold_cpu` de sempre**, o sigui que amb l'escala apagada no mou res i mana la fila `Speed:` (docs/60).

## Apagar tot el que es pot apagar

> **Cap maquinari s'afegeix sense la seva política d'energia.** Dormir és l'única manera d'estalviar
> bateria, i una peça que només se sap encendre està feta a mitges.

Tres preguntes abans d'escriure el driver d'una peça nova, i les respostes van al document de la
placa, no al cap de qui la va escriure:

1. **Té una alimentació que es pot tallar?** S'encén just abans d'usar-la i es torna a apagar de
   seguida; mai encesa «per si de cas».
2. **Té un mode de repòs propi?** (el panell IT8951E té `PON`/`POFF`, el GT911 accepta reset, el
   SHT30 fa una mesura i torna a dormir.) S'hi entra quan el sistema dorm i quan ningú la mira.
3. **Pot despertar el sistema?** Si pot, ha de sortir a `power.caps().wake` i ha de ser una font de
   despert de debò: una promesa que el maquinari no compleix és pitjor que no tenir-ne.

I el que hi ha avui, sense prometre res que no s'hagi mesurat:

| Rail o peça | Estat |
|---|---|
| Main power hold (**GPIO2**) | **Encesa sempre**: sense ella la placa s'apaga. Deixar-la anar és l'últim pas d'**apagar-la** (`poweroff`), i la seqüència sencera és la del fabricant: **GPIO23** (alimentació del panell), **GPIO5** (ports HY2.0), **GPIO2** i son profund del xip. Amb el cable posat el corrent no cau, i per això l'últim pas és el son: la placa calla igualment (mesurat al codi de `M5Paper_FactoryTest`, `Shutdown()`) |
| Alimentació del panell (**GPIO23**) | **Apagada**, i hi queda fins que arribi el driver del panell (docs/90) |
| Alimentació dels ports HY2.0 (**GPIO5**) | **Apagada**, igual |
| Targeta SD | **No té interruptor**: el que hi hagi al slot consumeix mentre la placa és encesa. És un fet de la placa i no una decisió |
| BM8563 (pila de botó) | No la governa el sistema: la pila la manté quan no hi ha corrent. El que consumeix la I2C quan està en repòs **no està mesurat** |
| Llums WS2812 | Un color encès consumeix mentre hi és; el nucli els apaga quan l'app marxa (docs/30) |

**L'agafada del corrent va la primera, i això era un error de dos segons** (0.189.24, l'amo: *«El poweroff deixa la placa
tonta? no puc arrencar-la sense punxarla a un usb?!»*): el **GPIO2** s'aguantava des de `caps()`, i `caps()` arriba
**després del splash** —un `gc16` del panell sencer, segons de tinta—. El commutador del SY7088 deixa anar la placa **al
voltant d'un segon** després de prémer la tecla, o sigui que amb la bateria la placa **s'apagava a mitges de la seva pròpia
arrencada** i només el cable la sostenia. Ara es fa **abans de qualsevol altra cosa**: a `setup()` de la placa i a la
primera línia de `kernel::boot()`, que és com ho fa la pròpia biblioteca del fabricant (`M5EPD::begin()` fa
`enableMainPower()` a la primera instrucció). És `IPlatform::hold_the_power()`, una crida que a l'emulador només compta
(`emu::held_the_power()`) i que a les plaques que no aguanten el seu corrent amb un pin no fa res.

**I encendre-la quan està apagada és una tecla, no un GPIO**: la placa Paper no té cap manera d'engegar l'ESP32 des dels
botons, perquè **quan està apagada l'ESP32 no té corrent**. Les dues úniques entrades són el **PWR del dial, premut i
aguantat uns 2 s** (ho diu el manual del fabricant: *«Power on: Press and hold the power button (rotary switch)»*), que és
un circuit, i **l'alarma del BM8563**, que arriba al mateix circuit d'alimentació i és el que fa servir `M5.shutdown(5)`
de l'exemple oficial `RTC_WakeUp`. **Amb el cable posat és una altra història** (0.189.24): la placa no es pot apagar
—ho diu el fabricant— i el que la deixa callada és el **son profund**, que abans s'armava sense cap despertar i deixava
una placa que només un reset tornava a engegar. Ara el son arma **`ext0` sobre el GPIO38** (la tecla PWR, que és del domini
RTC), i prémer-la la torna a despertar; amb la bateria el corrent ja ha caigut abans d'aquesta línia i l'armat no vol dir res.
Un `esp_sleep_enable_ext1_wakeup` sobre GPIO37/38/39 seria un **son amb el corrent aguantat** (una tecla desperta i la
pàgina torna a començar), que és una altra cosa que `poweroff`, i és el que fa el **`deepsleep`** de la 0.189.25: la placa
**no baixa el GPIO2**, adorm el panell i baixa la GPIO23 i la GPIO5 i arma **`ext0` sobre el GPIO38**; una premsa de la
tecla del dial la torna a engegar. **El repòs costa**: el xip i vuit megues de PSRAM en self-refresh són uns quants
mil·liamps i no zero, o sigui dies de bateria i no mesos, i per això és una comanda a part (`deepsleep`, la lluna de la
targeta, `sys.deepsleep()`) i no el que fa `poweroff`.

**I des de la 0.190.15 el xip del rellotge no es desarma en aquesta son**: la placa només en té una (`IPower::sleep`) i el
que decideix si el rellotge queda armat és **l'hora** que li han dit, no qui la demana. Amb una alarma a la cua —també si
és una persona qui demana la son— el rellotge es queda armat i el seu `INT` torna a engegar la placa si el corrent se'n va
de debò, i el temporitzador del xip la torna si el corrent s'aguanta; sense cap alarma el rellotge es desarma, perquè ningú
no ha demanat que torni sola (docs/60). `sleep_with_the_keys` ja no existeix al HAL: una placa amb tecla dorm amb
`sleep(kDeep, 0)`.

**I la tercera porta és el dit, i la diu el `IPower` d'aquesta placa** (0.190.16): `wake_on_touch()` /
`set_wake_on_touch()` són la pregunta i el commutador, apagat per defecte. Amb el commutador encès, la baixada del Paper **no talla
`kPanelPowerPin`** —el GT911 viu en aquell rail i un controlador sense corrent no sent ningú—, reposa el vidre i arma `ext1` sobre el
**GPIO36** amb `ESP_EXT1_WAKEUP_ALL_LOW`: el GT911 porta la línia avall quan un escombrat té un marc, i amb un sol pin «tots baixos» és
«aquest baix». **I la línia no s'arma fins que el xip l'ha deixada anar** (M5Unified #91): el GT911 la té baixa mentre hi ha un marc que
ningú no ha llegit —i la torna a polsar mentre l'amfitrió no llegeix—, o sigui que una son armada amb la línia ja baixa desperta a
l'instant, i una altra vegada a cada intent. La baixada llegeix l'estat i l'escriu a zero (`ITouch::flush`, el `M5.TP.flush()` de
l'original) i espera que GPIO36 sigui alt abans d'armar; si no ho és al cap d'un segon, el dit no és una porta d'aquella son i el rail
del panell es torna a tallar (llevat d'un despert per una alarma, que el guarda per la imatge). El que costa és el corrent del panell i
del tàctil durant tota la son, i per això ve apagat. `ext0` (la tecla) i `ext1` (el dit) conviuen: són dues condicions del bloc RTC i la placa es desperta amb la que
arribi primer. **I el xip diu quina de les dues ha estat** (0.190.19): `ESP_SLEEP_WAKEUP_EXT1` és `WakeCause::kTouch` i `EXT0` és el
botó, o sigui que el registre del despert diu «un dit al vidre» o «la tecla del dial» i no les dues coses alhora.

**I una baixada que no ha tocat el vidre no baixa el rail del panell** (0.190.19): `IPower::sleep(mode, at, keep_the_panel)` és el
paràmetre que ho diu, i el Paper el rep quan el run ha estat un despert per una alarma sense ningú al davant. El controlador del panell
es queda amb el seu estat i la imatge que ensenya —el que costa és el corrent del repòs del controlador— o sigui que el despert següent
no ha de reinicialitzar el panell ni repintar-lo. Les tres
baixades de la placa queden així: **`poweroff`** talla el corrent (mesos, i només la tecla del dial), **`sleep <hora>`**
talla el corrent amb una alarma que la torna a engegar, i **`deepsleep`** deixa el corrent posat amb una tecla per tornar.
El que **no** es pot fer és despertar un xip que no té corrent: això no ho fa cap placa.

**I la quarta cosa que se sap fer amb el corrent és no gastar-lo esperant** (0.190.63, l'amo: *«[X] Light sleep instead of wait. Aplica
lightSleep allá on puguis»*). `IPower::nap(max_ms)` és un **son lleuger amb hora de tornada curta**: el xip atura els rellotges, la RAM i
l'estat no es perden (no és un reset) i el temporitzador del RTC el torna; la resposta és sempre, o sigui que qui l'ha demanat segueix el
seu camí. `can_nap()` és la pregunta prèvia, perquè les portes del despert són les de la placa:

| placa | `can_nap()` | per què |
|---|---|---|
| Paper | **sí** | la tecla del dial (GPIO38), **la línia del GT911** (GPIO36, que cau mentre hi ha un dit i puja quan el marc s'ha pres: és el flanc que un son lleuger vol) i la consola |
| ATOM, Matrix, T-Koala, ESP32 | **sí** | la tecla de la placa i la consola |
| T5 E-Paper S3 Pro | **no** | la seva consola és el **USB del xip** i un son lleuger atura aquell perifèric: el prompt s'ensordiria a cada becaina |
| l'emulador | **no** | el PC no dorm, i un run que s'aturés a posta només faria més lentes les proves |

La consola és **la porta que no es pot perdre**: `esp_sleep_enable_uart_wakeup(0)` i, si el xip no la pren, la becaina no es fa. Cada
porta s'arma amb `gpio_wakeup_enable` (nivell baix, que és el que fa una tecla a massa i la línia oberta del tàctil) i **es desarma
tota en sortir** amb `esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL)`: l'IDF guarda els despertars en una estructura estàtica que
el son profund també llegeix, o sigui que una becaina que deixés la consola armada acabaria despertant un son profund per una tecla que
ja no és —i el compte del temporitzador es posa a zero amb ells (`esp32_note_wake_cleared`), o el `disarm` de després demanaria al xip
que tragués una cosa que ja no hi és— (docs/60, docs/95).

### Els camins de la dormida, i el tàctil (0.200.55)

**L'amo: *«revisa tots els camins d'apagada per sleep (hauria d'haver un sol camí!)»*.** Hi havia **cinc** maneres de baixar la placa i
el panell es tornava a posar de **tres** maneres diferents, una de les quals estava lligada a un commutador que no hi té res a veure. La
taula, que és la que aquesta versió deixa escrita perquè no es torni a descosir:

| camí | qui el demana | què fa al tàctil en baixar | què li fa en tornar |
|---|---|---|---|
| **la becaina del torn** (`open_the_sleep` + `close_the_sleep`) | el bucle, quan no té res a fer | `open_the_nap_doors` arma **totes** les línies (el vidre inclòs) pel **nivell**; `rest_the_lines` en surt posant el registre de tipus que va desar | **`power::the_glass_has_woken_up`** → `touch::rearm` |
| **la becaina que el xip fa sol** (`esp_pm` + el pany `the_doors_are_shut`) | l'IDF, dins del `pop`, amb les portes obertes | les mateixes (les obre el camí de dalt) | el mateix `close_the_sleep` |
| **la becaina que demana una app** (`power.sleep{mode='light'}`) | una app | `Esp32Power::sleep` → `open_the_nap_doors` (les mateixes portes) | **el mateix** `the_glass_has_woken_up`, des de `request_sleep` |
| **el son profund** (`SleepMode::kDeep`) | la política d'oci, una alarma, `power.sleep` | `T5S3`: amb *Wake on touch* apagat, `sleep_now` (el xip s'adorm) **i el reset subjectat**; amb el commutador encès, el xip es queda despert i escombrant; `Paper`: els rails del panell baixen | **és un reinici**: `hold_the_power` deixa anar els panys i fa el pols del reset, i `Gt911::probe` torna a obrir el vidre sencer |
| **l'apagada** (`power_off`) | la persona | `Paper`: `glass_->rest()` i els rails a zero (el GT911 perd el corrent); `T5S3`: el `BATFET` | el botó, i una arrencada en fred |

**I la regla que en surt és una**: **el que arma una línia pel nivell és el camí de la placa, i el que la torna a fer una vora de baixada
és el controlador, en un sol lloc** (`kernel::power::the_glass_has_woken_up`, que crida `touch::rearm`). Abans hi havia tres sortides d'un
son lleuger i només una demanava res al vidre —la becaina del bucle, i **només amb «Wake on touch» encès**—, i la T5S3 (on `can_nap()` és
fals, o sigui que l'única dormida lleugera possible és la que demana una app) era justament la banda on aquesta crida no passava mai. El
registre ho diu una vegada per run: `POWER: the glass's line is a falling edge again after the light sleep` (docs/50, docs/60, docs/95).

**I el que el xip contesta quan encara no ha carregat la seva configuració no s'hi escriu a sobre** (0.200.55): the controller a deep
sleep left asleep answers at `0x8140` before it has loaded `0x8047`, so the block read back is a hundred and eighty-six zeros —and the
driver used to write the checksum of that empty block and the `fresh` byte that makes it the chip's own, asking for a rate and a line mode
it could not take. `Gt911::set_config_byte` now refuses a block that is not a configuration (`x_max` or `y_max` zero), says it once
(`TOUCH: the glass has no configuration to change yet`) and leaves the unit's own settings alone (docs/50, docs/95).

**I el son profund no l'escolta mai, la becaina sí** (0.190.152, l'amo: *«l'UART si que ha de despertar el lightSleep, si no no es pot
usar la shell per serial (es menja caràcters) pero no de DeepSleep»*). Són dues preguntes i les dues s'han de fer per separat: el
**commutador** de la pestanya Battery (`cfg.uart_wake`, clau `uartwake`, `cfg uartwake on|off`) diu si la persona vol que el cable
desperti la becaina, i la **placa** diu si la seva consola pot ser una porta amb `IPower::the_console_can_wake()` — el T5 S3 Pro
contesta que no, perquè la seva consola és el USB del xip. Amb les dues a favor, s'arma a `nap()` i al `sleep light` explícit; a
`SleepMode::kDeep` no s'arma mai, perquè el camí del son profund neteja **totes** les fonts abans d'armar les seves portes. Una
becaina que es mengi el que una persona escriu és pitjor que no estalviar res, i tancar aquesta porta deixa un avís a `CFG`
(docs/30, docs/60).

### Les portes del son profund de la T5S3, i la que no ho pot ser (0.191.5)

L'amo: *«el T5S3 pro te problemes amb el deep sleep…. revisa el codi del fabricant i descobreix com fer deepsleep amb IO48, alarma rtc i
touch al panell táctil com a fonts de wake»*.

**Primer, la resposta dura: `IO48` no pot despertar aquest xip d'un son profund, i no hi ha cap manera de fer-ho per programari.** Un
ESP32-S3 només accepta com a porta una línia del domini de l'RTC, que són **GPIO0 a GPIO21** —`SOC_RTCIO_PIN_COUNT` val 22, i
`esp_sleep_is_valid_wakeup_gpio()` és literalment `RTC_GPIO_IS_VALID_GPIO()`—, i la crida de l'IDF ho diu pel seu nom:
`gpio 48 is an invalid deep sleep wakeup IO`. I a aquesta placa **GPIO48 és `EP_CKV`**, el rellotge vertical del panell
(`#define EP_CKV (48)` al `docs/pin_define.md` del fabricant): una **sortida** que aquesta casa mou per pintar i que no té res a dir sobre
quan s'ha de despertar. El son lleuger sí que accepta qualsevol GPIO (`gpio_wakeup_enable` + `esp_sleep_enable_gpio_wakeup`), i per això
el botó `S3` i la consola hi són com a portes de la becaina; el son profund, no.

**Les tres portes que aquesta placa té de debò**, i totes tres són al domini de l'RTC:

| porta | pin | qui la baixa | què cal perquè sigui una porta |
|---|---|---|---|
| el BOOT del mòdul | **GPIO0** | una persona | res: és el que arma el fabricant (`esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)`). **El defecte**: és un pin *strapping* i premut en el moment del reset, la placa arrenca en mode de descàrrega |
| l'alarma del rellotge | **GPIO2** | el PCF8563, quan salta la seva alarma | que la seva línia sigui alta abans d'armar —si ja és baixa, la porta és oberta i el despert seria immediat, i el codi la deixa fora i ho diu— |
| el tàctil | **GPIO3** | el GT911, quan una escombrat té un dit a sobre | «Wake on touch» encès, el controlador **despert** i escombrant tot el son |

**I el que el fabricant deixa comentat al seu codi és una pista falsa**: `// esp_sleep_enable_ext1_wakeup((1UL << KEY_BTN),
ESP_EXT1_WAKEUP_ANY_LOW);`. Aquell `KEY_BTN` **no està definit enlloc** del seu repositori, i el botó de debò de la placa —el `S3`— penja
de l'expansor amb la seva interrupció a **GPIO38**, que tampoc és de l'RTC. No és que no el volgués: és que no hi ha cap pin per on fer-ho.

**El que aquesta placa fa amb el mínim** (la decisió de l'amo, 24/11: *«Res més: el BOOT i l'alarma, i prou (consum mínim)»*): el
commutador «Wake on touch» queda **apagat de sèrie** i el controlador del tàctil es subjecta en reset abans de dormir, que és el que menys
gasta; el botó `S3` no s'hi afegeix (no pot). O sigui que les portes d'una placa així són **el temporitzador, el BOOT i l'alarma del
rellotge**, i la línia de la baixada les diu abans de baixar:

```
[I][POWER] deep sleep with nothing to come back for: its doors are the timer, the BOOT key (a short press: held down
           it wakes in the ROM's download mode) and the clock's alarm (the board's own key cannot wake a deep sleep)
```

**I l'avís de la premuda curta no és un detall**: GPIO0 és el pin *strapping* del mode de descàrrega i el xip el torna a mirar en el reset
que és un despert, o sigui que una premuda llarga arrenca la placa al carregador de la ROM i sembla morta. No hi ha res a fer per
programari —quan el xip mira el pin, aquest codi encara no corre—, i el que es pot fer és dir-ho on una persona ho llegeix.

**I dues coses estaven malament d'aquesta banda**, les dues trobades llegint el seu `ui_sleep()` al costat del nostre `sleep()`:

- **El reset del tàctil es subjectava baix sempre.** El fabricant ho fa (`digitalWrite(BOARD_TOUCH_RST, LOW)`, `gpio_hold_en`,
  `gpio_deep_sleep_hold_en()`) perquè el seu son només torna amb el BOOT, però nosaltres ho copiàvem **també quan «Wake on touch» era
  encès**: un reset baix i subjectat deixa el GT911 en repòs forçat, o sigui que no escombra, la seva línia no baixa mai i la porta que
  s'acabava d'armar no s'obria mai. El dit no podia despertar la placa, i el codi deia que sí. Ara el reset només es subjecta quan el vidre
  **no** és una porta, i un controlador que s'havia adormit (perquè el commutador era apagat en una dormida anterior) es desperta amb
  `wake_up()` abans de ser-ne una.
- **El rail del LoRa i del GPS** només s'apagava a l'arrencada. El fabricant el tanca al seu `ui_sleep()`
  (`io_extend_lora_gps_power_on(false)`) i ara també es tanca abans de baixar: una placa amb aquell rail encès dormiria amb el
  mòdul alimentat i el GPS escrivint al seu port.

**I la línia del despert ja no enganya.** `esp_sleep_get_wakeup_cause()` només sap dir «una línia de l'`ext1`», i el rellotge del xip ho
traduïa a *«woken by a finger on the glass»* tant si havia estat un dit com el BOOT com l'alarma. Ara la placa contesta quina de les tres
ha baixat —`esp_sleep_get_ext1_wakeup_status()`, que dona el mapa de pins— per una porta nova del HAL (`IPower::the_door_that_opened()`), i
les dues línies ho diuen amb el seu nom:

```
[I][BOOT] back from a deep sleep, woken by the clock chip's alarm: an alarm, nobody in front, the glass is not touched
[I][POWER] last sleep #3 after 184203 ms up: armed clock+key+glass, open nothing, low lines c1 k0 g0, and it came back by the key of the board
```

### Una clau que no pot fer res no es pinta (0.191.9)

L'amo: *«el poweroff no funciona? està endollat i es queda amb el botó poweroff activat, però no veig l'splash de poweroff»*, i després:
*«si no es pot apagar endollat, simplement no mostris el botó»*.

**La targeta del sistema preguntava a la placa per gairebé totes les seves claus i no per l'apagat**: la creu (`can_be_left`), la fletxa
(`views()`), la roda (`g_present.settings`), el candau, la lluna (`can_deep_sleep`) i les tres de la ràdio (`available()`). `Poweroff` era
`return true` i prou. I amb el cable a dins, la T5S3 **no pot tallar-se el corrent** —el carregador la sosté, i és la regla del fabricant, que
el seu exemple diu amb `battery_25896_is_vbus_in()`—, o sigui que la clau es pintava, la persona la premia i no passava res.

Ara `key_is_there` pregunta `power::can_power_off()` com totes les altres, i la fila de dalt de la targeta **canvia de tres a quatre claus**
segons la placa:

| placa | la fila de dalt |
|---|---|
| amb pany a la font i sense cable | **Poweroff** · Sleep · Reboot · Lock |
| amb el cable a dins, o sense pany | Sleep · Reboot · Lock |

**I el camí del prompt deia dues coses contràries en dues línies seguides**:

```
lunok> poweroff
powering off...
this board cannot cut its own power: it holds nothing to switch off, or the cable is keeping it up
```

El «powering off» s'escrivia **abans** de preguntar. Ara es pregunta primer i en surt una de les dues: la promesa, o el motiu. **I la
negativa ja no toca res**: fins avui es tancava l'app —amb els seus comiats i la pàgina perduda— i tot seguit es deia que no, o sigui que la
placa es quedava encesa havent fet la meitat de la feina.

**I si el corrent no marxa tot i que la placa ho podia** —un bus que no contesta, un carregador que refusa—, el vidre no es queda dient que
sí: la imatge de la baixada es treu, la pàgina de casa torna i el log ho diu.

### El retorn d'un son neteja el vidre a fons (0.191.8, i el bot sense imatge a la 0.191.10)

L'amo: *«al tornar de deepsleep has de netejar la pantalla a fons»*, i després: *«i es neteja bé la pantalla quan el sistema arrenca o
desperta?»*. La resposta, mirada al registre i no suposada:

| camí | qui neteja el vidre |
|---|---|
| **despert d'un son profund** | `splash::wash(kGc16)` de tot el panell, abans que cap pàgina dibuixi (0.191.8) |
| **arrencada amb la imatge del sistema** | el propi `splash`: `show` i `show_plane` demanen un `gc16` de tot el panell, o sigui que la imatge **és** el rentat |
| **despert d'una alarma** | ningú, i és a posta: el vidre dorm i el que hi ha és la imatge que el son hi va deixar (0.190.19) |
| **arrencada sense imatge** | ningú fins a la 0.191.10 → ara `splash::wash(kGc16)` |

L'últim era el forat: sense imatge, el que quedava era `ui::owe_the_page()`, que paga **la vista** (540×892 a 0,48) i prou, o sigui que
els quaranta-vuit rengles de la barra i els vint de la franja de baix només rebien el `gld16` de la barra —que sobre tinta fosca deixa
fantasma— i la placa ensenyava l'ombra del rellotge i de la ratlla de l'execució anterior.

### Una franja sencera que té una altra pàgina a sota neteja (0.200.42)

L'amo: *«neteja amb la qualitat que toqui»*. El fantasma de dalt no era només del bot: **cada vegada que la pàgina de sota la barra
canviava** —una app que arrenca, una pàgina que torna del vidre sencer, una mida nova— la franja es pintava sencera amb `gld16`, que no
fa cap parpelleig i deixa dos setzens del que hi havia més un de brutícia. Sobre la lletra negra de la pàgina que hi havia, el paper de
la barra aterrava al nivell tretze en lloc del quinze, i en sortir de la pantalla sencera es llegia la primera lletra del títol de la
pàgina dins de la barra.

Ara dues portes i dos modes, que és el que el canvi demana: **una franja que es pinta perquè el que té a sota és d'una altra cosa**
(`g_whole_changed`: `refresh()`, `show(true)` i el primer torn del bot) va amb **`gl16`**, que neteja els setze nivells amb un sol
parpelleig; i **una franja que només es torna a dibuixar perquè una icona ha aparegut i el títol té més o menys lloc**
(`signs_changed`) es queda amb `gld16`, perquè allà sota no hi ha res que no sigui seu. Les caixes de l'hora i del títol no es toquen:
una caixa no canvia la pàgina de sota.

### Al tornar d'un son, el `splash hide` va abans de l'app (0.192.2)

L'amo: *«al tornar de deep sleep has de fer splash hide abans de continuar amb l'app»*.

El retorn té dues meitats i fins avui només una rentava. Quan **hi ha algú** al davant, `kernel::boot` renta el vidre sencer abans de
demanar la pàgina de casa (0.191.8). Però quan el despert és **d'una alarma** el vidre es queda dormit a posta i el boot **no toca res**;
si més tard una pàgina ha de sortir —l'alarma que aixeca el Clock, la pàgina de la persona que torna—, `shell::run_app` es limitava a
marcar **el deute de la pàgina**, i un deute es paga amb **la vista** (540×892 a 0,48) i amb **el mode que demani l'app**: el dibuix del
son es quedava a les dues franges del sistema —que no són de cap app— i a tots els forats on la pàgina no té res, i un `du` o un `gl16`
sobre aquella tinta la deixava a mig esborrar.

Ara `run_app`, quan troba el vidre dormit, el desperta i fa **`splash::hide()`** —el vidre sencer amb un `gc16`— **abans** que l'app
dibuixi. Dues coses que la fan encaixar:

| cas | qui renta |
|---|---|
| el despert d'una persona | `kernel::boot`, abans de demanar la pàgina de casa; `run_app` troba el vidre despert i no paga res |
| l'alarma que aixeca una app, o una pàgina que torna amb el vidre encara dormit | `run_app`, abans de la primera tinta de l'app |
| una app amb imatge pròpia (`shows_a_picture`) | ningú aquí: la imatge renta el vidre sencer una mica més avall, i dues passades seguides serien mig segon per res |

### Tot splash neteja el paper sencer (0.192.1)

L'amo: *«tot splash ha de fer neteja completa del paper.»*

Les portes d'aquest fitxer eren tres i una feia una altra cosa: `show` (la imatge d'un moment) i `show_plane` (un pla del vidre)
demanaven **`gc16` del panell sencer** des de sempre, i `hide()` —el «torna a paper», que és el que fa `splash hide`, el que fa una
app amb `ui.splash_hide()` i el que es paga quan una baixada no passa— demanava **`gld16`** des de la 0.190.42. Un `gld16` sobre la
tinta d'una imatge o d'una pàgina no la treu: la deixa a mig esborrar, i el que s'ha vist és el dibuix del son o la pàgina d'abans
en forma de fantasma.

Ara **totes tres demanen setze nivells del vidre sencer**, i la porta ho diu: `splash::wash()` ja no té mode, perquè l'únic que el
cridava amb un `gld16` era `hide()` i una porta que només sap dir una cosa no ha de preguntar-la. El preu és el parpelleig de mig
segon que el `gld16` estalviava, i el que es compra és que darrere d'un splash no hi quedi mai res que no sigui paper.

### Què porta la cel·la quan la placa baixa, i què ha costat (0.192.0)

L'amo: *«Vull que el sistema posi al log la carrega de la batería i l'hora abans d'entrar en poweroff o DeepSleep, així si et despertes
molt ràpid ho podrem saber. També comptar el consum de batería mentre dorm/apagat.»*

Una placa que s'ha adormit de debò i una que ha tornat a l'instant tenien **el mateix registre**: el de la baixada. El que les separa és
el que la cel·la ha perdut mentre no hi era ningú, i per això la mesura són dues línies i una fila a la botiga.

**Abans de baixar** (`power::note_the_load_before_the_way_down`, cridada pel son profund i per l'apagada):

```
[I][POWER] the deep sleep at 21:47 UTC: 4020 mV, 82 % of the cell, 943 mAh left, 74 mA going out
[I][POWER] the power off at 21:47 UTC: 4080 mV, 88 % of the cell, 1012 mAh left, 0 mA at rest
```

**I l'arrencada que ve la llegeix, la compara i la gasta** (`power::say_what_the_way_down_spent`, a `power::boot`):

```
[I][POWER] the board was asleep 10 min (21:47 UTC → 21:57 UTC): the cell 4020 → 4014 mV and 82 → 81 %, and 12 mAh gone = 72 mA on average
[I][POWER] the board was off 50 min (21:47 UTC → 22:37 UTC): the cell 4080 → 4072 mV and 88 → 87 %, and 12 mAh gone = 14 mA on average
```

Tres coses la fan honesta:

| què | com |
|---|---|
| **els mV i els punts** | a totes les bandes (`IPower::battery`) |
| **els mAh i la mitjana de mA** | només a la banda amb comptador de coulombs (`IPower::battery_detail`, el BQ27220 de la T5S3); el que no se sap queda a `-1` i la línia diu *«this board cannot count the charge»* |
| **l'hora** | la del rellotge de la placa, i una placa que no en té ho diu i ensenya els números igualment, sense una mitjana que seria una divisió inventada |

**La fila va a la botiga abans de `settle_before_leaving`** (`power/before`, `kind hora mv punts mAh mA`): una escriptura després d'aquell
punt es quedaria a la RAM i el xip se l'enduria. I **una fila gastada no es torna a llegir**, perquè un despert que trobés la fila d'un
altre run comptaria dues vegades el mateix consum.

### El despert que deia ser una alarma i era una persona (0.191.11)

L'amo: *«Revisa de nou el DeepSleep, al donar al botó de Sleep no s'apaga, i al tornar no neteja???»*.

`esp_sleep_get_wakeup_cause()` només sap dir «ha estat una línia», i a la T5S3 **les tres portes del son profund són la mateixa línia** de
l'`ext1`: l'alarma del PCF8563 (GPIO2), el BOOT (GPIO0) i el dit (GPIO3). El que hi havia fins a la 0.191.10 era `RtcClock::last_wake()`,
que contestava «el rellotge» sempre que el PCF8563 tingués l'indicador d'alarma posat —i l'havia posat el son anterior, o una alarma ja
entregada—. Amb aquella resposta el nucli creia que la placa havia tornat **per a una alarma**, i una alarma no toca el vidre:
`display::set_the_glass_asleep(true)` fa que **tota** pintada es quedi a la memòria. El que una persona veu és una placa que torna amb el
dibuix del son al vidre, la seva pàgina no apareix mai i el vidre no es neteja.

Ara la pregunta té nom i la contesta qui té el mapa de les línies:

```cpp
enum class Door : uint8_t { kUnknown = 0, kTimer, kKey, kGlass, kClock, kMore };
virtual Door the_door_that_opened() const;
```

`hal_t5s3` la respon amb `esp_sleep_get_ext1_wakeup_status()` i els tres pins, i el nucli en fa la política: **una línia que és una persona
mana sobre el rellotge** —si el dit o el BOOT són entre les que han baixat, hi ha algú al davant i el vidre s'ha de despertar—, i una placa
que no ho sap dir contesta `kUnknown` i deixa la resposta del seu rellotge com estava. La línia de l'arrencada en surt dient la veritat:

```
[I][BOOT] back from a deep sleep, woken by the key of the board: a person, the page comes back
[I][UI] the glass comes back from a sleep: washed whole with gc16
```

**I una baixada que la placa refusa no deixa el dibuix del son al vidre.** `power::request_sleep` pinta la imatge, espera la tinta i llavors
demana a la placa que baixi. Si la placa diu que no —cap porta que es pugui armar, un `ext1` que el xip no pren, l'hora que ha passat mentre
s'escrivia la sessió i es pintava el dibuix—, el que quedava era una placa **encesa** amb el dibuix del son i l'app ja tancada. Ara es fa el
mateix que quan una apagada no passa: la imatge es treu, la pàgina de casa torna i el log ho diu.

**I el camí de baixada diu on s'atura**, perquè el registre d'una placa adormida i el d'una que ha tornat a l'instant eren el mateix text:

```
[I][POWER] deep sleep with nothing to come back for: its doors are the timer, the BOOT key (…)
[I][POWER] the chip stops here: a line after this one is a chip that came back
```

**I el rentat del vidre deixa la seva línia des de la 0.192.4**: les pintades de `splash` van **directes a l'`ISurface`** i no passen per
`display::present`, que és qui escriu `[D][GLASS] flush …` —o sigui que una passada de tot el vidre era **invisible al registre** i el d'un
retorn que netejava i el d'un que no es veien igual: no es veien—. Ara `splash::wash()` diu el que ha pintat i quant ha costat
(`the whole glass, gc16, 320 ms: paper`), que és la línia que diu si el panell ha pres el rentat o no.

**I l'ordre del tàctil, que el registre va ensenyar** (0.191.11): la baixada de debò portava `[W][I2C] write to 5d failed (ESP_FAIL)` just
abans d'adormir-se. El `T5Power::sleep` subjectava `TOUCH_RST` baix —el que fa el fabricant— i després `arm_the_doors` li enviava el son del
GT911 per I2C (`writeCommand(0x05)`): el bus cridava un xip en repòs forçat. Ara el son del controlador va **primer** i el reset subjectat
és **l'últim** que se li fa, dins `arm_the_doors` i només quan les portes ja són armades, o sigui que una baixada refusada no deixa el vidre
sense tàctil fins al proper reinici.

El dibuix del son el pinta `splash` **fora de la pàgina de ningú** (`hal::ISurface`, no el canvas), o sigui que la primera pàgina d'un run
que torna el deixava a tots els forats: l'app pinta **el seu damage** i la tinta vella es queda on ella no té res —i a les dues franges del
sistema, que no són de cap app—. El deute de la pàgina (`ui::owe_the_page`) ho tapava a mitges, perquè el que paga és **la vista** i no el
vidre.

**Ara es paga al vidre i abans que cap pàgina dibuixi**: `splash::wash()` és la mateixa passada que `hide()` —el panell sencer, no la
vista— i des de la 0.192.1 **sempre `gc16`**, tant al despert d'un son com a `splash hide`:

```
[I][BOOT] back from a deep sleep, woken by the power coming back: a person, the page comes back
[I][UI] the glass comes back from a sleep: washed whole with gc16
```

Després d'aquest rentat la pàgina **no deu res**: el que queda sota la primera pàgina és paper, i el primer dibuix de l'app només pinta les
seves caixes.

**I no es paga quan el vidre dorm**: un despert per una alarma no toca ni un píxel a posta (0.190.19) i el que hi ha al vidre és la imatge
que el son hi va deixar; quan la persona hi sigui, la pàgina que arribi neteja. El preu del rentat és una passada sencera del panell —al
T5S3, uns vuit-cents mil·lisegons— i és el que val un vidre net.

## La consola

Els primers bytes que surten per un terminal a 115200 **no són nostres**: abans que el PAL obri la consola el
xip ja ha imprès el que imprimeix la seva ROM (la línia de reset i l'`ets Jun 8 2016…`) a **74880
bauds**, i un terminal a una altra velocitat en llegeix una pila de bytes `0x00`. El que sí que és nostre
és netejar **l'entrada**: `pal::init()` buida el que hagi arribat i el nucli espera que la línia calli
abans de llegir la primera ordre. **No espera un rellotge** (0.190.21): la UART compta els flancs del
pin RX, ensenya el nivell de la línia i guarda els bytes que ningú no ha llegit, i
`IConsole::wait_quiet()` torna quan no hi ha hagut cap flanc ni cap byte i la línia és alta durant
~12 ms —el màxim del RX timeout del xip, 126 símbols a 115200—. El quart de segon és només el
**sostre** d'una línia que no calla; un `break` (línia baixa) no compta com a quiet, i un byte a la
FIFO o a l'anella del driver tampoc. Amb bateria, el pont de l'altra banda no té corrent i el pin
queda flotant: l'espera li posa el pull-up intern, que és el que fa que «alta i quieta» sigui
«ningú no parla».

### Què triga una tecla a arribar al prompt (0.190.190)

L'amo: *«podem fer mes responsiu el teclat al port serie? … suposo que el torn del nucli»*. No era el torn, i tampoc la becaina: el
camí d'un byte té **quatre** estacions i les dues que pesaven s'han retallat.

| Estació | Abans | Ara |
|---|---|---|
| El perifèric rep el byte | ISR del driver, ring de 1 024 B | igual |
| **El fil del PAL s'assabenta** | preguntava `available()` **cada 5 ms** | **la cua d'esdeveniments del driver**: la ISR el desbloqueja |
| El torn el recull | `pop` de la cua, despertat per l'event | igual |
| **L'eco al terminal** | **la línia sencera a cada tecla**: `\r` + prompt + tota la línia | **un byte**, quan el cursor és al final |

- **La cua del driver és la interrupció** que l'amo preguntava, i ja hi havia el perifèric per fer-la: `uart_driver_install` amb
  `queue_size` fa que la ISR hi deixi un `UART_DATA` i el fil del PAL s'hi bloquegi amb `portMAX_DELAY`. **Els bytes no es toquen**:
  l'event diu que n'hi ha i qui llegeix és el torn. I a la banda del **USB-Serial-JTAG**, que no té driver amb cua (es llegeix la FIFO a
  mà), el sondeig baixa de cinc mil·lisegons a un.
- **L'eco era el que més es notava**: [`redraw_line`](/home/sharek/code/lunokOS/lib/kernel/src/shell.cpp:423) reescrivia la línia sencera
  per cada caràcter, o sigui que escriure una ordre de seixanta caràcters eren set bytes de prompt més seixanta **a cada tecla**, i el
  cost creixia amb el que ja havies escrit. Amb el cursor a la dreta de tot, ara s'escriu el caràcter i prou; quan el cursor és al mig,
  o hi ha espais a esborrar, es reescriu, que és quan el redibuix és el que cal.
- **El que no s'ha tocat**: el `wait` del torn (fins a un segon quan no hi ha cap app) no canvia la latència, perquè l'event el desperta;
  i la becaina no hi entra mentre tecleges, perquè cada byte renova el comptador de quietud i el gate és de deu segons.

### El terminal del cable: qui llegeix les tecles ara (0.190.222)

L'amo: *«Vull una migració completa de la shell a aquest terminal serie. Poder moure el cursor, fer efectes, i colors dona molta vidilla :)»*.
El que hi ha a sota del prompt continua essent el mateix shell, i el que canvia és **qui llegeix els bytes**. Són tres decisions i cap és
gratuïta:

- **Un sol lector**. El component `console` porta `linenoise`, que llegeix per `stdin`; si el fil `pal_rx` continués avisant el torn i el torn
  continués llegint, hi hauria **dos editors** sobre el mateix ring i les tecles es repartirien a sorts. Amb el terminal enlaire
  (`IConsole::has_a_line_editor`) **el torn no llegeix** —`read()` contesta zero— i el fil del PAL **no avisa**, però segueix **buidant la
  cua d'esdeveniments** del driver: la ISR de la UART hi deixa un `UART_DATA` per ràfega i una cua plena fa que el driver cridi i perdi
  events, que és una avaria al registre que no és cap avaria.
- **Un sol camí d'escriptura**. Amb el terminal, tot el que el nucli escriu —el registre, una taula, un avís— passa pel `write` del VFS i
  no per la FIFO del perifèric. Dues plomes al mateix paper es trepitgen: una línia de registre cauria **al mig** d'una comanda que s'està
  editant i el cursor de `linenoise` quedaria descol·locat.
- **I el terminal és multitasca** (0.190.243, l'amo: *«el terminal serie ha de ser multitasca… per poder seguir atenent al usuari encara que
  la pantalla estigui robant molt temps de torns»*): **dues tasques i el torn no toca el filferro**. `pal_rx` llegeix i edita la línia;
  **`pal_tx`** s'inicialitza amb la consola i queda esperant, i el que el nucli escriu es deixa en una **cua de 2 KB** (del munt, que la
  DRAM de la Paper no en té per a una de fixa) que aquesta tasca buida en trossos contigus —dues escriptures no es barregen mai—. El torn
  només espera si la cua és plena, amb un sostre de 200 ms. **I les escriptures que no passen per la cua** (`linenoise`, la sonda i el
  rentat, que són del component) **es fan amb la cua buida**: `flush` abans de cada una. El buidatge té dos passos: la cua i després el
  registre del perifèric, o el que quedés a la cua no arribaria abans d'un `poweroff` (docs/30, docs/75).
- **El driver del VFS, i les dues consoles no es tracten igual**. `linenoise` llegeix del descriptor 0, i per això la consola ha de ser al
  VFS amb una lectura que **bloquegi**. A la **UART0** el driver ja hi era des de la 0.190.190 (amb la seva cua) i només cal donar-lo al VFS
  amb `esp_vfs_dev_uart_use_driver`; els finals de línia es posen explícits (`ESP_LINE_ENDINGS_CR` a l'entrada, `LF` a la sortida) i
  `stdin` sense buffer. **I `LF` a la sortida vol dir «no toquis res»** (0.190.237, `components/vfs/vfs_uart.c`: el CR només s'insereix
  quan el mode **no** és `LF`), o sigui que els `CRLF` que aquesta casa escriu a mà surten sencers — que és el que la documentació de la IDF
  demana (*Console → Configuring UART*: el terminal envia CR en prémer Enter i espera **CR LF** per baixar de línia). El mode `CRLF` del
  fabricant (`esp_console_repl.c`) fa el mateix dibuix des de l'altra banda: el seu codi escriu `\n` i el driver hi posa el CR. Al **USB-Serial-JTAG** no hi havia driver des de la 0.190.91 —aquella banda llegeix la FIFO amb les crides de baix
  nivell— i el terminal en demana un: s'instal·la amb `usb_serial_jtag_driver_install` i es dona al VFS. **Si no arrenca, el terminal no
  s'encén**: `start_the_terminal` contesta que no i aquesta banda es queda amb el camí de bytes de sempre, perquè una placa sense terminal
  ha de tenir prompt igualment.
- **La sonda, una vegada i abans de tot**. `linenoise` mesura el prompt i l'amplada preguntant-ho a l'altre cap (`␛[6n`) i espera la
  resposta per `stdin`: en un conducte que no és un terminal —`pio device monitor`, `cat`— la resposta no arriba i el primer caràcter de
  cada línia es menjaria la sonda. O sigui que es pregunta amb `linenoiseProbe()` (mig segon, sense bloquejar) i, si no contesta ningú,
  **`start_the_terminal` diu que no i el shell es queda amb el seu editor**. El REPL d'Espressif (`esp_console_new_repl_uart`) no es fa
  servir perquè quan falla la sonda es queda amb un `fgets` en mode lleig, i el que aquesta casa té és millor. Els noms de comanda
  s'enregistren a `esp_console` **només** per al tabulador i les pistes (`esp_console_cmd_register` no demana cap funció), i el `help` de
  la casa no es toca: qui executa la línia és el `shell` (docs/30).
- **El que no hi passa**: `linenoise` neteja la línia amb `sanitize()` abans de tornar-la, i el que no és `isprint` en el joc de caràcters C
  **cau**. O sigui que al terminal del cable una lletra accentuada **no arriba** al shell —el camí de bytes, l'emulador i la consola del
  vidre no en perden cap—. És una limitació del component i es diu (docs/30, docs/85).
- **La memòria**: la línia més llarga són cent vint-i-set caràcters, l'historial setze comandes, i les línies acabades passen per una cua de
  quatre. Si la cua s'omple es deixa caure la més vella: una comanda perduda és pitjor que dues de seguides, però qui llegeix és el torn i el
  torn pot trigar.
- **Els codis d'escapament es filtren a la porta i no a l'escriptor** (0.190.226): el codi porta el color sempre i `shell::filter_ansi` el treu
  quan `ansi off`, a l'única porta del nucli cap a la consola i també a la línia del registre. El que la persona tria viu a `cfg/ansi` i
  **no es desa res que no hagi triat ella** (docs/30, docs/85).
- **I qui mana quan no ha triat ningú és la sonda** (0.200.14, l'amo: *«l'ansi sembla haver-se trencat, fes ansi off per defecte a menys que el
  sensor detecti ansi»*): `IConsole::speaks_ansi()` del PAL de l'ESP32 responia **sempre sí** des de la 0.190.231 —el raonament era que un
  cable pot portar codis encara que el monitor no contesti—, i amb el valor de fàbrica encès la placa enviava colors i esborrats a qualsevol
  cosa que hi hagués a l'altre cap. Ara `speaks_ansi()` contesta el que va contestar `ESC [ 6n` (`the_terminal_speaks_ansi`, que neix fals), i
  `shell::the_codes_go_out()` diu la regla sencera: **si `cfg/ansi` hi és, mana la persona; si no hi és, mana la sonda**. `ansi on` força els
  codis en un monitor que calla però pinta —el de `pio`, que es menja les respostes (docs/30, docs/50, docs/85).
- **La placa no s'ha de quedar clavada, i això mana sobre el cursor** (0.190.225, l'amo: *«S'ha quedat pillat i no podia moure el cursor»*,
  amb `task_wdt: CPU 1: pal_line` al registre): `linenoise` viu d'un **estat a la pila** —el buffer, el prompt i **l'amplada**— i d'una
  amplada mesurada a l'altre cap. Si la pila s'omple o la mesura surt malament, `refreshMultiLine` **divideix per zero** (en aquest xip, sense
  divisió al maquinari, la rutina de la llibreria dona voltes per sempre) i `refreshSingleLine` fa baixar un `size_t` fins que dona la volta:
  la tasca es menja el processador i l'`IDLE` del segon nucli no arriba a córrer. Dues defenses: **vuit kilobytes de pila** per a la tasca
  —eren quatre— i **l'amplada preguntada abans** (`␛ [ 6 n`, resposta `␛ [ files ; columnes R`); si no és d'un terminal de debò (vint
  columnes o més), el terminal no s'encén i el shell es queda amb el seu editor. I el registre diu quants bytes de pila queden després de la
  primera línia (docs/50, docs/75, docs/85).
- **El fil de la consola torna a fer sondeig** (0.190.225): mira el port cada mil·lisegon en lloc d'adormir-se a la cua del driver.
  **La interrupció no s'ha esborrat** —és a `pal_esp32.cpp`, dins d'un `#if 0` i amb el seu nom— i amb el sondeig la cua del driver es buida
  **sencera** a cada volta, perquè quan s'omple la ISR de la UART crida des de la interrupció (docs/50, docs/85).

- **I la sonda es renta quan no contesta ningú** (0.190.224): a un terminal la pregunta és invisible, però en un monitor que no ho és queda
  escrita com a `␛[5n` i és el primer que llegeix una persona en arrencar. Es tapa amb `\r` i vuit espais, i el registre diu què cal per
  tenir cursor i colors. **La llista de monitors que valen no és d'aquesta casa**: la documentació de la IDF 5.1 (*Console → Line
  editing*) diu que un monitor que només ensenya els bytes crus del port no pot conviure amb l'editor de línia, i que els que se sap que
  funcionen són **GNU screen, minicom i `esp-idf-monitor`** (o `idf.py monitor`); `pio device monitor`, amb qualsevol filtre, **no** n'és un:
  es menja les respostes del terminal. **No hi ha interruptor per forçar-ho**: sense resposta, `linenoise` es menjaria les tecles que una
  persona escriu fins que en sortís una `R` (docs/50, docs/85).
- **La mida de la vista es pregunta de debò** (0.190.233, l'amo: *«al ser una sessió ansi, pots obtenir el tamany de la vista, oi?»*): dues
  preguntes i cap és `ESC[6n` a seques. Primer **`ESC[18t`** (*report window size in chars*, extensió d'xterm), que contesta
  `ESC[8;files;columnes t` —les dues dades de cop i el cursor quiet— i que **no és estàndard**: xterm.js la implementa però l'apaga per
  defecte (`windowOptions.getWinSizeChars`) i el VS Code l'encén. Si calla, el mètode de `linenoise` (`getColumns`): `ESC[999C` clava el
  cursor al marge dret i `ESC[6n` torna la columna, que **és** l'amplada, i el cursor es restaura amb `ESC[nD`. **Fins la 0.190.232 es
  preguntava `ESC[6n` sol** i es deia amplada a la columna on era el cursor —que al registre de la IDF és la llargada de l'última línia de
  log, perquè acaba en `\n`—, o sigui que el número del registre no era la mida de res. Es desen les dues (`g_columns`, `g_rows`) i **zero
  files vol dir «no ho ha dit»**. El motiu del rebuig també és un motiu: `kNoTerminal`, `kNoSize` o `kNoVfs`, perquè dir «no terminal» quan
  la sonda ha contestat és un registre que menteix (docs/30, docs/85).
- **I les taules de la consola es poden llegir** (0.190.238): les tintes són sis i són les de la casa (el cian clar del prompt, el gris del mig
  del vidre, el verd i el vermell de `log.cpp`), i les taules es fan amb `title`, `row` —una clau de divuit columnes comptada en caràcters
  visibles— i `row_inline`. `stats` no passa pel shell i per això filtra la seva taula amb el mateix `shell::filter_ansi` i la mateixa decisió
  `shell::ansi_on`: una segona regla per al mateix commutador seria la mena de cosa que aquesta casa no vol (docs/30, docs/85).
- **I cada línia del registre té la forma del registre** (0.190.289, l'amo: *«També hi ha alguns missatges al log que no estàn en el format
  del sistema»*): `log_say` deixava una frase **sense** el prefix `[I][TAG]`, i una línia que no té la forma de les altres no es pot grepejar
  amb elles. Les del botó de sota el vidre i les de tres pulsacions van ara per `log_printf(KLogInfo, "BUTTON", …)` i les de la son i el
  despert per `log_printf(KLogInfo, "POWER", …)`. Les paraules són les mateixes i l'etiqueta diu qui parla; el `power: ` del començament sí
  que ha marxat —era la manera de dir la mateixa etiqueta dues vegades— (docs/30, docs/50).
- **I una sessió oberta pel cable ensenya l'art de l'amo** (0.190.232): cinc línies de caixes en blanc i blau (`ESC[0;97m`, `ESC[0;94m`,
  `ESC[0;34m`), el dibuix que l'amo va triar a `data/res/logo2.ans`, que es diu quan una sessió s'obre —el primer Enter amb el terminal
  tancat— **i no a l'arrencada**, on sortiria a cada flaix. Va **darrere** `login: a new session`, que segueix dient què ha passat, i **només
  al cable**: `a_wire_console()` és la mateixa porta que el pany del son, o sigui que la consola que es penja (el vidre, l'emulador, les
  proves) no el diu. **Els bytes del `.ans` són dins del nucli i no es llegeixen del disc**: `data/res` viu a `littlefs` i canviar-hi una
  lletra vol `uploadfs`, que reescriu la partició sencera — i al ATOM, sense targeta, s'endú `/data` amb el registre de la bateria a dins.
  Cada línia del literal acaba en `CRLF` (el `.ans` porta `LF` sol) i l'últim codi és un `ESC[0m`, perquè **l'art no pinti el prompt**
  (docs/30, docs/70).
- **I es pinta a la dreta, amb la sessió i no a la cantonada** (0.190.234, l'amo: *«posala alinada a la dreta a dalt, el més alt possible i
  el més a la dreta possible»*, i després *«massa alt, es perd amunt amb el retorn de carro i també veig com salta de la dreta a l'esquerra
  abans de pujar»*). **Un terminal que fa scroll no té cantonada**: posar el dibuix a la fila u de la vista fa que el primer salt de línia de
  la sessió el faci pujar i se n'endugui la primera línia, i el següent la segona. O sigui que l'art es pinta **en el seu lloc**, just darrere
  de `login: a new session` i línia a línia, i puja amb el que la persona escriu com qualsevol altra línia. La dreta es troba **sense
  preguntar la mida**: a cada línia, `ESC[999C` deixa el cursor clavat al marge dret —el terminal no el deixa passar, sigui quina sigui
  l'amplada— i `ESC[58D` el torna enrere l'amplada del dibuix menys un (les cinc línies fan 59 columnes). **El cursor s'amaga mentre es
  col·loca** (`ESC[?25l` / `ESC[?25h`): el que s'ha de veure és el dibuix i no el camí. La mida que la 0.190.233 mesura només serveix per no
  dibuixar de més (un terminal que declara menys de 59 columnes o menys de 5 files no rep l'art), i **sense ANSI no es dibuixa res**
  (*«Si no hi ha ansii, no mostris l'art»*). **I sota el dibuix, centrada en les seves 59 columnes**, va la llegenda en blanc i negreta
  (`ESC[1;97m`): la versió i la placa (0.190.239) — centrada al dibuix i no a la pantalla, que és de qui és la llegenda (docs/30, docs/85).

### La shell té la seva tasca, i el que no pot fer ho demana (0.190.244)

L'amo: *«la Shell en una tasca independent no pot arrencar apps per si sola, les envia a una cua perquè el nucli les pugui executar. Per matar
una app el mateix. S'envía a la tasca del torn i allà es mata o s'arrenca l'app. Aquestes cues han de ser protegides amb mutex»*.

Fins aquí la línia es llegia en una tasca (`pal_rx`), s'escrivia en una altra (`pal_tx`) i **s'executava al torn**: el terminal era
multitasca i l'ordre de les tasques era el pitjor possible, perquè la línia esperava el torn i el torn esperava la línia. Ara són tres
peces:

- **`lunok_shell`**, la tasca nova: s'inicialitza **tot just després que la shell tingui el seu estat i abans de les alarmes, de l'app de la
  sessió i de la pàgina de casa** (0.190.246) i es queda esperant (`IConsole::wait_for_a_line`, vint mil·lisegons de sostre) el que `pal_line`
  hi deixa. **L'ordre és el que la fa útil**: en una T5S3 cada pàgina de l'`epdiy` és un `draw` de tres-cents a quatre-cents mil·lisegons, i
  una tasca que naixés després de l'app de casa deixaria el port mut tota l'arrencada (l'amo ho va veure: els registres de l'`epdiy` i cap
  prompt). Les línies que arribin mentre l'arrencada encara va queden a la cua i el torn les fa al primer `poll`, i **la resta de l'arrencada
  es fa amb el pany del torn a la mà** perquè l'eco d'una tecla no entri mentre es munten el vidre i l'intèrpret.
  **Sis kilobytes** de pila: llegeix, fa l'eco i deixa la línia a la cua, o sigui que les comandes que pinten es fan a la pila del torn, on es
  feien abans de tot això. Prioritat per damunt del torn, i no li lleva res: passa la vida esperant. **I aquesta pila és a la PSRAM des de la
  0.192.95** (`xTaskCreateWithCaps`), com la de l'editor de línia i les dues del cable: una pila no és codi ni un buffer de DMA, o sigui que
  és el que la casa gran té de sobres (docs/75). **Però només on el xip ho permet** (0.200.37): a l'ESP32
  `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY` val `n` de sèrie —la seva pròpia Kconfig diu que *«tasks cannot be safely run with their
  stack residing in external memory»*— i `xTaskCreateStaticPinnedToCore` crida `abort()` si la pila no és interna, o sigui que demanar-hi
  PSRAM era la Paper que no arrencava; a l'S3 val `y` i la pila hi va com sempre (`esp32/stack.h`, `the_stack_can_be_in_the_extra`).
- **`kernel/orders`**, la cua: **quatre línies** de cent vint-i-vuit bytes amb **mutex** (`pal::make_lock`) i **el qui la demana**. Aquest
  últim no és un detall: al cable la sessió arrenca **tancada** (0.190.184, perquè el xip pugui fer becaines), i la línia d'una persona tancada
  **obre la sessió i no s'executa**; una ordre del sistema —la pàgina de casa d'una arrencada— ha de córrer igualment. Sense la distinció, el
  primer `home` de cada arrencada se'l menjava el `login` i la pàgina del sistema no sortia mai a la placa (0.190.251, docs/30). Des de la 0.190.245 no hi passen
  «arrencades» sinó **comandes senceres**: la shell només llegeix i fa l'eco, i el que ha escrit una persona és una línia en aquesta cua. El que
  no hi cap **es refusa dient-ho**: una comanda perduda en silenci seria una tecla que no ha fet res, i qui la veu refusada pot tornar a prémer
  Enter. El torn les buida al començament de cada volta (`shell::carry_out_the_orders` → `take_a_line`), **abans de l'app**, o sigui que una
  comanda es fa al mateix torn en què arriba (docs/30).
- **`kill`**, la comanda nova: tanca l'app que és al vidre. És una comanda normal perquè totes les comandes es fan al torn; fins avui, des del
  prompt no hi havia cap camí per tancar-ne una de fons.

**I el torn té el pany a la mà** (`kernel/the_turn`, fet a l'arrencada amb el de la cua): el pren per a la volta sencera i el deixa anar
**just el temps de l'espera d'esdeveniments** —quan no hi ha res a fer—. La tasca de la shell no executa cap comanda, o sigui que l'únic que
encara toca del torn és **l'eco del camí de bytes** (`feed` escriu la tecla i, si una app és al davant, la dona al seu intèrpret), i per això
el pany continua essent aquí. El resultat és el que l'amo demanava: el prompt i l'eco segueixen vius mentre el panell pinta, i el que es fa de
debò es fa sempre al fil de sistema (docs/30).

**Què no ha canviat, i es diu**: al PC (`pal_host`) no hi ha tasques —`pal::tasks_are_here` contesta que no, el pany és nul i `start_a_task`
diu que no— i el torn serveix la consola ell mateix amb `shell::serve_once(0)`, que és el que la suite i l'emulador esperen (docs/85). Allà la
línia es deixa a la cua i el torn la buida dins del **mateix** torn, o sigui que res no canvia de moment.

**I el que això tanca**: la 0.190.244 deixava `splash`, `panel` i `wipe` corrent a la tasca de la shell amb el pany a la mà. Des de la
0.190.245 **no hi ha cap comanda que s'executi fora del fil de sistema**, o sigui que el que pinten també pinta el torn (docs/30).


### Una sola ploma al filferro, i les línies de la IDF a casa (0.190.247)

L'amo, amb el registre a la mà: *«Les repintades de epdiy es veuen al canal sèrie!! no havíem quedat que tot anava al log circular del kernel?»*.
Dues coses, i cap de les dues era nostra:

- **Les línies `I (761007) epdiy: …` són de la llibreria**, no d'aquest codi: escriuen amb `ESP_LOGx`, i el `vprintf` de la IDF les posa
  **directe al descriptor de la consola**, sense passar ni pel registre circular ni per la regla de què surt pel cable. **El ganxo**
  (`esp_log_set_vprintf` a `pal::init`) les porta a `hal::say_a_line`, que és el mateix pou que les nostres: el registre, el mirall i la cua.
  Una línia de la IDF ja ve feta i no se li posa cap prefix; el que canvia és on va.
- **I quatre tasques escrivint al mateix paper**: la shell, el registre, l'editor de línia i `pal_tx`. El que hi havia era un pany **per tros**
  de cua. Ara hi ha **la ploma del filferro** ([`LunokSerial`](/home/sharek/code/lunokOS/lib/pal_esp32/src/pal_esp32.cpp)): un mutex recursiu
  fet amb l'objecte, pres per l'escriptura **sencera** i deixat anar a la sortida, o sigui que dues línies de tasques diferents no es barregen.
  **I no s'espera amb la ploma a la mà quan la cua és plena** —qui la buida és `pal_tx`, i un pany retingut seria un pany mort—: es deixa anar,
  s'espera un mil·lisegon i es torna a provar. El que queda fora del pany és el que l'editor de línia escriu pel VFS pel seu compte
  (`linenoise`), que només es podria agafar posant-hi un driver propi (docs/30, docs/50).

### El dibuix del `login` que arribava trencat (1.0.0)

L'amo: *«als m5-atom passen coses rares amb el serial»*, i el que es veia era el dibuix del login amb el codi
d'un color imprès al mig (`4m`), el dibuix desplaçat molt a la dreta i un caràcter partit (`��`). No era el
terminal ni el baud: eren **els codis d'escapament que no arribaven**.

El dibuix són **1 991 bytes amb codis ANSI = 173 ms a 115 200 bauds**, i arriba al filferro en una trentena
d'escriptures petites. **Però el que es trencava no era el temps: eren dos escriptors.** `linenoise` dibuixa el prompt
i l'eco amb `fwrite(stdout)` —és codi del component i no se li pot dir que escrigui enlloc més— i el fd 1 anava al
`_write` de la IDF, que és **una altra via cap al mateix UART** que la cua d'aquest PAL: dues tasques, cap ordre entre
elles i cap manera d'esperar-les. D'aquí el prompt a destemps, el prompt entremig d'una comanda i els codis partits.
**La solució és una de sola: el descriptor de sortida és nostre.** fd 1 i 2 es registren amb un VFS propi
(`wire_write_from_the_descriptor`) que escriu a la **mateixa cua** i amb la **mateixa ploma**, i `stdout` va sense
buffer (`_IONBF`): la comanda i el prompt són ara a la mateixa cua, un darrere l'altre, i no es poden creuar. A la banda
del USB-Serial-JTAG no es fa —allà el filferro és del driver de la IDF, amb el seu pany i les seves interrupcions, i el
descriptor ja té el seu camí—.

**Sobre el control de flux**, que és el que sembla que hi falta: la UART de l'ESP32 en té de maquinari (RTS/CTS) i de
programari (XON/XOFF), però al M5 ATOM el pont CP2104 **no té aquestes línies cablejades a l'ESP32** (el DTR i el RTS
del pont van al circuit de reset i d'arrencada) i `XON/XOFF` no és fiable amb un registre que pot portar qualsevol byte.
**I no cal**: amb `tx_buffer_size = 0` el driver bloqueja quan la FIFO és plena, o sigui que el xip no perd res; el que
perdia eren les tres portes de sota, i totes tres són tancades:

- **La cua del filferro té un sostre** ([`LunokSerial::write`](/home/sharek/code/lunokOS/lib/pal_esp32/src/pal_esp32.cpp)):
  quan la cua de 2 KB és plena, qui escriu esperava com a molt **200 ms** i llavors **abandonava la resta en
  silenci**. Ara espera fins que hi càpiga (el cable és l'únic límit) i, si algun dia abandona, **ho compta**:
  `mem` té una fila `wire left behind` que només surt quan no és zero. Si aquesta fila no hi és, allò que falta al
  port és del terminal i no del sistema.
- **`flush` també tenia sostre de 100 ms**, i el dibuix en demana 173: l'editor de línia dibuixava el prompt
  sobre un dibuix que encara sortia. Ara mira **la cua i el tros que ja ha sortit de la cua però encara va al
  cable** (`wire_in_flight_`) —una cua buida no és un filferro quiet— i el sostre és d'un segon, cinc vegades el
  pitjor cas d'una cua plena.
- **`uart_write_bytes` es cridava una vegada i el que no hi cabia es perdia**, perquè els bytes ja havien sortit
  de la cua. Ara té el mateix bucle que el camí del USB-Serial-JTAG.

Dues notes de per què es veia així: `\x1b[58D` és l'ordre de sis bytes que torna el cursor enrere del marge dret,
i quan cau el dibuix sencer queda desplaçat; i `\x1b[0;34m` tallat deixa `4m` imprès com si fos part del dibuix.
El que és **del maquinari i no del codi**: l'ATOM Lite és un ESP32-PICO-D4 **sense PSRAM** i **sense vidre**,
o sigui que tot el que el sistema diu passa pel cable i la cua arriba al `login` ja carregada del log de
l'arrencada — per això es veia aquí i no a una placa amb vidre (docs/30, docs/75).

**I la pàgina de casa ja no la comença l'arrencada**: `kernel::boot` demana `shell::ask_for_the_home_app()`, que escriu `home` —la comanda
que arrenca l'app de `cfg home` **sense targeta**, 0.190.249— a la cua de comandes, i el torn l'executa al primer torn. O sigui que la pàgina del sistema arriba **després** del `boot`, amb el cable viu, i
**al darrere del prompt** (`&`): una persona pot demanar coses mentre el llaçador és al vidre (docs/30, docs/40).

## Interfícies de la PAL

```cpp
enum EventType : uint16_t {  // POD de mida fixa, cap punter de qui
  kEventNone, kEventConsoleRx, kEventConsoleOwner, kEventTimer, kEventAlarmDue,
  kEventPromiseDone, kEventAppExit, kEventPower, kEventSystem, kEventTypeCount
};
struct Event { uint16_t type; uint16_t a; int32_t b; };

class IQueue {
 public:
  virtual bool push(const Event& ev, uint32_t timeout_ms) = 0;  // 0 = prova un cop
  virtual bool pop(Event& out, int32_t timeout_ms) = 0;         // <0 = per sempre
  virtual uint16_t size() const = 0;
  virtual uint16_t capacity() const = 0;
};

class IConsole {
 public:
  virtual size_t write(const void* data, size_t len) = 0;
  virtual size_t read(void* data, size_t len) = 0;   // el que hi hagi ara; no bloqueja
  virtual bool wait_quiet(uint32_t quiet_ms, uint32_t cap_ms);  // la línia ha callat; `cap_ms` és el sostre
  virtual bool virtual_terminal() const;  // si el que hi ha a l'altra banda és una sessió que es pot penjar

  // **El terminal de debò** (0.190.222): qui edita la línia, i si hi és.
  virtual bool has_a_line_editor() const { return false; }   // si algú altre que el nucli llegeix les tecles
  virtual bool speaks_ansi() const { return false; }         // si l'altre cap entén els codis (cursor, color, esborrar)
  virtual void set_the_prompt(const char* text) {}           // el prompt el dibuixa qui edita la línia
  virtual int start_the_terminal(const char* const* names, uint8_t count) { return 0; }  // <0: no n'hi ha
  virtual int take_a_line(char* out, size_t cap) { return -1; }  // 1: línia, 0: cap, <0: paciència
  virtual bool wait_for_a_line(char* out, size_t cap, int32_t timeout_ms) { return false; }  // la mateixa, esperant-la (0.190.244)
};

class ISystem {
 public:
  virtual IQueue* queue() = 0;
  virtual IConsole* console() = 0;
  virtual int64_t millis() const = 0;      // monòton, mai enrere
  virtual void reboot() = 0;
  virtual bool reboot_requested() const = 0;
  virtual uint32_t random() = 0;           // el soroll del xip, remenat (vegeu «Els números de la placa»)
  virtual HeapInfo heap() const = 0;       // free_bytes, min_free_bytes
};

bool init();  void shutdown();  ISystem& system();
void set_random_seed(uint32_t seed);      // zero és «sembra'm tu»; a la placa no fa res

// **El que creua tasques** (0.190.244): la PAL és l'única capa que sap fer un pany i una tasca a les dues bandes. A la placa un mutex
// recursiu i `xTaskCreate` amb la pila en bytes; al PC un punter nul —que no costa res— i una tasca que contesta que no (docs/85).
using Lock = void*;
Lock make_lock();  void take_lock(Lock);  void give_lock(Lock);
bool tasks_are_here();
bool start_a_task(const char* name, uint32_t stack_bytes, uint8_t priority, void (*entry)(void*), void* argument);
```

La consola de la PAL dona **bytes**, no línies. Qui parteix les línies, qui mira la seqüència de sortida
i qui fa l'eco és el nucli, perquè ho ha de fer igual a totes les bandes. **I aquesta segueix essent la regla**: les quatre portes de
`IConsole` que hi ha a sota (`has_a_line_editor`, `set_the_prompt`, `start_the_terminal`, `take_a_line`) **neixen totes amb resposta de
«no»**, i una banda que hi digui que sí assumeix ella l'edició de la línia: aleshores el nucli **no llegeix bytes** i no fa eco, i el que
li arriba és una línia sencera per `take_a_line` —o per `wait_for_a_line` quan qui la demana és la tasca de la shell i no el torn
(0.190.244)—, que desa al mateix `execute` de sempre. Avui només en diu que sí el cable de la IDF
(`pal_esp32/src/console_line.cpp`, docs/30); l'emulador i la consola del vidre no hi toquen res i es queden amb el camí de bytes (docs/85).

**I `speaks_ansi` és una cinquena pregunta que no és la de l'editor** (0.190.223): diu si el que hi ha a l'altre cap entén els codis
d'escapament, i és el que el nucli pregunta abans d'escriure'n un —el color del prompt i el `clear` que neteja la pantalla—. El terminal del
cable ho contesta amb la sonda; una canonada, un fitxer i el monitor d'un `pio` que no és terminal diuen que no. Les dues preguntes se separen
perquè una banda pot tenir el terminal sense l'editor (el driver del USB que no arrenca) i aleshores el prompt s'ha d'escriure igualment, amb
el seu color (docs/30, docs/85).

## Taula de capacitats

| Capacitat | Lite | Matrix | Paper | Emulador | Notes |
|---|---|---|---|---|---|
| `console` | ✓ | ✓ | ✓ | ✓ | UART a 115200 / stdin-stdout cru |
| `display` | — | — | ✓ amb l'IT8951 contestant | ✓ al model de la Paper (`Model::glass`), i `--no-display` el treu | El vidre: una app hi dibuixa i el nucli no hi pinta res de seu. S'anuncia quan `display()` no és nul —el controlador va contestar a l'arrencada—, i **a l'emulador el diu el model** (docs/50, docs/85) |
| `input` | ✓ | ✓ | ✓ | ✓ | Un botó a l'ATOM, tres tecles a la Paper i, a l'emulador, les del model |
| `touch` | — | — | ✓ amb el GT911 contestant | ✓ al model de la Paper (`Model::touch`), i `--no-touch` el treu | El dit que travessa el vidre. S'anuncia quan el xip contesta al probe (0x5D o 0x14): **a l'emulador quan el model en té** (la Paper; un ATOM no en té de cap manera), i el dit pot ser el **ratolí de la finestra** de `--gui`. El que l'emulador simula —la velocitat de mostra, el cost del bus i el marc que es pren— és a `docs/85` |
| `led` | ✓ | ✓ | — | ✓ al model que en té (no al del Paper) | El Paper no té cap llum |
| `imu` | — | ✓ | — | ✓ al model del Matrix | El Lite no en té i la crida respon `E_UNSUPPORTED` |
| `littlefs` | ✓ | ✓ | ✓ | ✓ | Obligatori: sense ell no hi ha apps |
| `sd` | — | — | ✓ amb targeta | ✓ amb `--sd`, si el model té ranura | Targeta SD per SPI (FATFS), muntada a `/sd` a **10 MHz**. Només s'anuncia si una targeta de debò ha muntat: al Paper quan n'hi ha una al slot, a l'emulador quan se li diu `--sd <dir>` **i** el model imitat la té (el Paper; els ATOM no en tenen) |
| `nvs` | ✓ | ✓ | ✓ | ✓ | Partició NVS / directori de fitxers |
| `rtc` | ✓ | ✓ | ✓ | ✓ | Dona l'hora mentre hi ha corrent. **Al Paper és de debò**: la BM8563 amb pila de botó es llegeix a l'arrencada i s'hi escriu a cada `set_epoch`, així que `time.caps().source` diu `"rtc"` i l'hora sobreviu a treure el cable (docs/60). A l'ATOM i al Matrix és el **domini RTC del xip**, que la perd |
| `rtc_wake` | ✓ | ✓ | ✓ | ✓ | Despertar pel temporitzador del RTC (i pel botó, a l'ATOM) |
| `net_wifi` | ✓ | ✓ | ✓ | ✓ | La ràdio de debò / la de mentida (docs/85); la del Paper és la del xip i **està provada a la placa** (31/10) |
| `net_http` | ✓ | ✓ | ✓ | ✓ | `esp_http_client` amb TLS / la pàgina falsa |
| `net_prov` | ✓ | ✓ | ✓ | ✓ | El component d'Espressif / l'AP de mentida |
| `battery` | — | — | ✓ | ✓ si el model té indicador, i **sense cap bandera** | El Paper la llegeix del divisor de GPIO35 i l'emulador, amb un model que en té (**el Paper; els ATOM no**), de **la bateria d'aquesta màquina passada per la mateixa corba** —el percentatge, no la tensió— o de `--battery-mv` si la línia de comandes en diu un, que mana. Només s'anuncia quan la lectura és un número que pot ser una cel·la; `charging` és **fals sempre** perquè cap d'aquestes bandes no té un pin per preguntar-ho (docs/30, docs/85) |
| `sleep_light` | ✓ | ✓ | ✓ | de mentida | Al PC el rellotge salta en comptes d'esperar |
| `sleep_deep` | ✓ | ✓ | ✓ | de mentida | A la placa, tornar vol dir arrencar |

`caps` i `sys.caps()` diuen el mateix i surten d'aquesta taula. Cada placa d'ESP32 **parteix de `esp32_caps()`** (10 de 19: consola, ANSI, NVS, rellotge, despert del RTC, els dos sons i la ràdio amb provisioning i pàgina) i afegeix només el que té de seu: el sistema de fitxers que munta, i doncs **13 de 19** al Lite, **14 de 19** al Matrix (que hi afegeix `imu`), **15 de 19** al Paper amb el SHT30 contestant, el vidre i el GT911, i sense bateria ni targeta —**16** amb la bateria llegida **o** la targeta, **17** amb totes dues, que és el màxim d'aquesta placa— i **el que diu el model** a l'emulador: **13 de 19** al de l'ATOM (**12** si el terminal no és ANSI), **14** al del Matrix i **17** al del Paper (que ja hi té la targeta `emulator/sd`, el vidre, el GT911 i **la bateria que es presta sola**; **16** si el terminal no és ANSI), que baixa a **15** amb `--no-touch --no-display`. I les dinou existeixen en algun model, comptant-hi l'emulador.

### Els dos ATOM no escalen el rellotge (0.190.227)

L'amo: *«busca el sistema de LightSleep que va dormitant entre torns de les plaques atom lite i matrix. Desactiva el Dynamic Frequency Scaling
per l'M5 Atom Lite i l'M5 Atom Matrix. Només per aquests dos models. Que vagin sempre a 240Mhz»*.

**Són dues coses dins d'una sola crida i se'n toca una**: `Esp32Power::set_cpu_range` diu a `esp_pm` el terra i el sostre de la freqüència
(**el DFS**) i si el xip pot dormir quan el planificador queda sense feina (**el son lleuger**, `light_sleep_enable`). Amb el terra i el sostre
en el mateix número, el son lleuger continua igual i el que desapareix és el viatge entre 80 i 240.

- **Qui ho diu és la placa**: `board::scales_the_clock()` a `board/identity.h` —**fals** al Lite i al Matrix, **cert** a la resta— i
  `IPower::scales_the_clock()` (resposta de sí per defecte) que `Esp32Power` llegeix d'allà. És la mateixa regla de sempre: ningú no escriu un
  `#ifdef` de placa.
- **El nucli pregunta un cop a l'arrencada** (`kernel::power::boot`): si la resposta és no, **no llegeix ni la velocitat ni la política desades**,
  posa el repòs a 240 i apaga la política; i el registre ho diu (`this board does not scale its clock: the cpu is always at 240 MHz, and the
  light sleep is untouched`). **El que hi ha desat no s'esborra** —una targeta NVS pot acabar en una placa que sí que escala—.
- **Les tres portes que canviaven el rellotge ho diuen i no fan res**: `power auto on`/el commutador de Settings (no toca res i ho diu),
  `power cpu <mhz>` (refusa tot el que no sigui 240 i diu per què) i el mask de passos (no s'aplica).
- **I l'emulador ho sap pel model** (`emu::Model::dfs`), o sigui que un ATOM emulat sempre va a 240 i un Paper emulat escala com sempre: és el
  que el cas `test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales` guarda (docs/85).

## Fitxa: M5 ATOM i ATOM Matrix

| | |
|---|---|
| Nom (`sys.board`) | `m5stack-atom` / `m5stack-atom-matrix` |
| Xip | ESP32-PICO-D4, 240 MHz, arrenca a 160 |
| Flash | 4 MB |
| RAM | 320 KB, **sense PSRAM** |
| Pantalla | La del model: el Paper i la T5S3 en tenen (960 × 540, quatre bits i el GT911 a sobre) i els ATOM i el T-Koala no |
| Entrada | Un botó a **GPIO39** (entrada només, la resistència la porta la placa) amb 10 ms de rebot |
| Llum | Lite: un **WS2812** a **GPIO27**. Matrix: **25 WS2812C de 2020** al mateix pin, sostre 20 |
| Sensor | Matrix: **MPU6886** a la I2C interna (G25/G21, 0x68). Lite: cap |
| Expansió | Un port Grove I2C (G26/G32) |
| Rellotge | Només el del SoC; el RTC del son és l'RC intern |
| Consola | Pont USB-sèrie, `/dev/ttyUSB*` |
| Son | **Cap** (0.200.75): ni lleuger, ni profund, ni becaina. `board::sleeps()` és fals i no hi ha `kCapSleepLight` ni `kCapSleepDeep` |

Conseqüències que aquesta placa imposa:

- És el **pitjor cas de memòria**: tot el que es mesuri aquí és el terra del sistema (docs/75).
- És el **cas sense pantalla**: tots els camins de «capacitat absent» es proven aquí primer.
- **I el cas sense son** (0.200.75, l'amo: *«els models m5-atom (tots) no tenen sleep ni light ni deep habilitat, les crides de shell son
  mokups i les crides lua retornen false. El sistema i els settings de cfg han d'anar acord amb la falta de sleep del esp32»*): el xip en
  sabria, però aquesta placa no el fa servir i **ho diu tota la cadena** —les capacitats no porten les dues fondàries, `sleep` del prompt
  respon `this board has no light sleep: it does not sleep at all`, `power` diu `sleep: none` i `wake from: none`, `power.caps()` de Lua
  torna fals a les dues, la política d'oci no hi baixa i **la pestanya Battery de Settings no ensenya cap de les quatre files del son**
  (docs/30, docs/60). El pany del son automàtic de la IDF tampoc no s'obre (`light_sleep_enable` és fals), o sigui que el xip no
  s'adorm entre torns ni amb el tickless engegat.
- **El Grove és I2C lliure**: si cal provar el camí d'un xip RTC de debò, s'hi pot posar un mòdul sense
  canviar de placa.

## Fitxa: ESP32 de DevKit (la placa del mínim)

| | |
|---|---|
| Nom (`sys.board`) | `esp32dev` |
| Entorn | `esp32`, amb la placa `esp32dev` que la plataforma ja porta |
| Xip | ESP32 estàndard (WROOM-32), 240 MHz, arrenca a 160 |
| Flash | 4 MB |
| RAM | 320 KB, **sense PSRAM** |
| Pantalla | No |
| Entrada | **Cap tecla**: la família llegeix la **GPIO39**, i a un DevKit no hi ha res connectat |
| Llum | **Cap**: la família pinta a la **GPIO27**, i no hi ha cap xip que ho escolti |
| Sensor | Cap |
| Rellotge | Només el del SoC |
| Consola | La del pont USB-sèrie |

**Per a què hi és: per provar el mínim.** És el `esp32dev` de tota la vida, la placa més corrent que
hi ha, i és el terra de la memòria i de les capacitats: si un canvi no hi cap, no cap enlloc. **No és
la fitxa de cap aparell venut**: només s'ha compilat, no s'ha flashejat mai, i això es diu.

Què hi fa el sistema: el mateix que a l'ATOM menys el que aquesta placa no té —el llum, la tecla, el
sensor inercial i el vidre—. Comparteix `hal_esp32` (que és el HAL de la família) i `pal_esp32`, i el
que és seu és només la identitat, a `lib/board_esp32/`. El camí d'entrada i de sortida d'una app és la
consola, i la sortida del llum no té xip que la rebi: `led.play` escriu a un pin que no va enlloc.

Es mesura amb `pio run -e esp32-devkit-idf` cada cop que es toca la memòria: **107 008 B de RAM estàtica de
327 680 (32,7 %) i 2 081 225 B de flash de 3 145 728 (66,2 %)** (2/11). No té fila a la taula de
capacitats perquè seria la de l'ATOM amb guions a sobre, i diria dues vegades el mateix.

## Fitxa: LilyGO T5 E-Paper S3 Pro (0.190.29, el primer xip que no és un ESP32)

| | |
|---|---|
| Nom (`sys.board`) | `lilygo-t5s3-epaper-pro` (la placa del fabricant és `H752-01`) |
| Entorn | `lilygo-t5s3`, amb la definició del projecte a `boards/lilygo-t5s3-epaper-pro.json` |
| Xip | **ESP32-S3-WROOM-1**, 240 MHz, arrenca a 160 |
| Flash | 16 MB, la taula `partitions_16mb.csv` (4 MB d'app i 11,9 MB de disc) |
| RAM | 320 KB, i **8 MB de PSRAM OPI**, tota mapejable |
| Pantalla | **ED047TC1, 4,7", 960 × 540, setze nivells, en paral·lel i sense controlador** — el driver no hi és encara |
| Entrada | La tecla BOOT del mòdul (GPIO0). El botó `S3` de la placa és a l'expansor PCA9535 i arribarà amb ell |
| Llum | **El LED blanc de retroil·luminació del panell, a GPIO11, amb PWM** (0.190.99): no és cap tira —un sol punt, sense color— i el HAL la declara `KBacklight`, o sigui que la governa el nivell que una persona tria i no el color d'una app. La fitxa deia «cap» perquè el driver és posterior (docs/30, docs/50) |
| Sensor | Cap (té **LoRa SX1262**, que des de la 0.192.49 escolta, i GPS, sense driver) |
| Rellotge | **PCF85063** (0x51) amb pila de botó, i el del SoC. El full del fabricant en diu PCF85063 i el seu exemple `rtc_pcf8563` en diu PCF8563: és el mateix mapa de registres, i el de la placa afegeix l'any de quatre xifres |
| Bateria | **BQ27220** (0x55) d'indicador i **BQ25896** (0x6B) de càrrega, per I2C. La cel·la que el comptador té escrita al seu *data memory* és de **3000 mAh**, la que la placa va portar de fàbrica (vegeu l'apartat del carregador) |
| Consola | La UART0 del xip, **GPIO43/GPIO44**, que també van al GPS |

**Per què és una fitxa i no una línia a la del Paper**: perquè **el xip no és el mateix**. Fins a la
0.190.29 totes les plaques d'aquest projecte eren ESP32-D0WDQ6 i `hal_esp32` era, de fet, el HAL del
xip *i* de la família alhora. L'ESP32-S3 té els seus propis caps de PSRAM (`esp32/spiram.h` i no
`esp_spiram.h`), el seu propi repartiment d'SPI (`SPI2_HOST` i `SPI3_HOST` són els dos dispositius, i
no hi ha l'`HSPI` del D0WDQ6) i el seu propi joc de fonts de despertar. O sigui que aquesta placa és
**la prova que `lib/hal_esp32` és de la família i no del xip**: el que hi ha escrit és el que els dos
xips comparteixen, i el que no ho és viu a `lib/hal_t5s3/`.

**Què fa avui** (0.192.63): el prompt, les alarmes, la targeta, la NVS, la ràdio, l'hora del PCF8563,
el tàctil GT911, l'indicador de bateria, **el vidre**, **el LoRa, que només escolta** i **el receptor GNSS**.

**El LoRa d'aquesta placa** (`lib/hal_t5s3/src/lora_sx1262.cpp`, 0.192.49): un SX1262 amb els pins del
fabricant (`docs/pinmap.md`: CS 46, DIO1 10, RST 1, BUSY 47) i el rail `LORA_EN` de l'expansor, en el
**mateix bus SPI2 que la targeta** (SCK 14, MOSI 13, MISO 21), o sigui que el driver **afegeix un
dispositiu** a un bus que potser ja és a dalt en comptes d'inicialitzar-lo. El que sap fer és posar-se a
escoltar —`SetRx`, el nivell del canal amb `GetRssiInst` i el paquet amb `GetRxBufferStatus`,
`ReadBuffer` i `GetPacketStatus`— i **no té cap `SetTx`**: aquesta ràdio no parla, i la pàgina que la fa
servir (`apps/lora`) és un monitor de l'aire i no un aparell de comunicacions (docs/30). **El GPS del
mateix rail té el seu des de la 0.192.63** (vegeu el paràgraf del GNSS, més avall).

**El receptor GNSS d'aquesta placa** (`lib/hal_t5s3/src/gps_m10q.cpp`, 0.192.63): les potes del fabricant
(`docs/pinmap.md` §GPS) són **GPIO43 per al TX del xip cap al RX del mòdul i GPIO44 a l'inrevés**, el rail `LORA_EN` de
l'expansor —**el mateix del LoRa**, o sigui que encendre'l encén els dos i apagar-lo callaria la ràdio, i per això el
driver del receptor no l'apaga mai— i **cap línia d'interrupció**: el mòdul no avisa, i el que arriba es llegeix a cada
volta de bucle (`gps::poll`). **Aquesta placa pot fer servir les potes 43 i 44, que són les de la UART0, perquè la seva
consola és el USB natiu** (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` i `CONFIG_ESP_CONSOLE_UART_NUM=-1`): el driver obre la
**UART1** i la porta allà amb la matriu del xip, o sigui que no toca res del que el sistema ja té. **I la placa pot portar
dos mòduls amb el mateix peu** —la `MIA-M10Q` de u-blox a **38 400 bauds** i la `L76K` de Quectel a **9 600**—, o sigui
que el driver prova **el de la Quectel primer** —és el que obre l'exemple del fabricant—, espera mil dos-cents mil·lisegons una
**frase sencera amb el segell bé** i, si no en sent cap, canvia al de la u-blox: una placa muntada amb l'altre mòdul no es queda
muda. Les cinc frases que llegeix són les que un M10Q dona de fàbrica (NMEA
0183: **RMC, GGA, GSA, GSV i VTG**), i qui les entén és **`hal::nmea`** (`lib/hal/src/nmea.cpp`, 0.192.90), que no sap què és
una UART i es prova al PC amb frases de debò (`test_nmea`). El **segell XOR es comprova** —una frase que no quadra no es
llegeix, perquè un caràcter perdut en un cable llarg dona un número que sembla una latitud— i **no s'envia cap trama de
configuració**: un UBX escrit a cegues és la mena de cosa que deixa un receptor en un estat que ningú sap desfer (docs/30,
docs/95). El que el fabricant sí que fa al seu exemple és parlar-hi (`$PCAS03`/`$PCAS04`/`$PCAS11` al L76K i UBX de
recuperació al M10Q): la comunicació és de dues direccions, i un receptor de fàbrica **no la necessita** perquè ja vomita el
seu cicle cada segon.

**Qui escolta i qui torna a lligar el cable** (0.192.90). El nucli llegeix el receptor **a cada torn** (`gps::poll`), que és
l'única manera en una placa sense la interrupció del mòdul; el que faltava era el que passa quan no hi ha res a escoltar. Tres
coses lliguen el cable ara:

1. **El sondeig vol una frase sencera i no un byte**: a un ritme equivocat la UART també dona bytes —el que dona és
   escombraries d'un marc trencat—, o sigui que el driver obre el ritme de la Quectel (9 600, el que obre el fabricant) i, si
   en 1,2 segons `hal::nmea` no ha entès **cap frase amb el segell bé**, prova el de la u-blox (38 400). Abans es creia que el
   mòdul parlava amb el primer byte i es podia quedar enganxat al ritme dolent per sempre.
2. **Un vigilant al torn**: si el mòdul és volgut i fa vuit segons que no arriba cap frase, es tanca la UART i es torna a
   sondar; si el mòdul no hi és, es reintenta amb una espera que dobla (mig minut, un, dos… fins a vuit) perquè una placa sense
   receptor no pagui un sondeig de dos segons i mig cada mig minut. **Apagar-lo és d'una persona** (`gps.off` i el commutador):
   el vigilant no el torna a encendre.
3. **I el que la pàgina ha de dir**: `gps.caps().last_error` és el que el driver sap —«no contesta ni a 9 600 ni a 38 400»—, i
   la pàgina del cel l'ensenya quan no ha arribat cap frase.

**I la pàgina del cel diu QUINA de les quatre coses passa** (`gps` 0.1.10, l'amo: *«no aconsegueixo mai la posició»*): no tenir
posició té quatre motius i cada un es remeia d'una manera diferent, o sigui que la primera línia de la caixa diu quin és —
**el commutador tancat** (`the receiver is off`, i el botó de baix és el que l'obre), **el mòdul callat** (`the module has not said
anything`, amb el motiu del driver i «check the wire and the bauds»), **cap satèl·lit a la vista** (`no satellite in view`: l'antena,
el cel o el rail) o **el cel vist i el cercle encara obert** (`no position yet`, amb els satèl·lits i les frases comptats)—. Abans
deia `no position yet` als quatre casos i qui tenia el receptor apagat llegia els zero satèl·lits com un problema d'antena. I les
dues paraules del cap (el subtítol i el peu) es pinten amb `gld16` **quan canvien**: una frase que s'escurça deixava la cua de la
vella al vidre (`the sky: 6 of 10 sats, dop 0.9/1.2/1.5in view`), perquè aquest panell no esborra sol (docs/30, docs/90).

**El que es llegeix i el que no**, que és el que 0.192.90 ha arreglat després de revisar l'exemple del fabricant: una posició
**de dues dimensions** (GSA tipus 2 o 3) és una posició —abans es descartava i la pàgina deia «no position yet» amb la
posició a la mà, i com que el GSA arriba després del RMC dins del mateix cicle, el que es veia depenia del moment de la
lectura—; les marques de «aquest satèl·lit compta» són del GSA i **sobreviuen al GSV** que escombra el cel (abans s'esborraven
i el mapa no ensenyava mai quins compten); `satellites_seen` és el que diu el GSV i **baixa** quan el cel minva (abans era un
màxim que no baixava mai); i el segle d'una data de dos dígits segueix la convenció de tothom —de vuitanta en amunt és el
segle passat— perquè una data de 1994 no es llegeixi com a 2094.

El driver del panell és
`lib/hal_t5s3/src/epd47.cpp` i el de l'expansor `lib/hal_t5s3/src/expander.cpp`, i el que hi ha dins
són tres coses que el Paper no havia de fer mai:

1. **El bus paral·lel**: vuit línies de dades i un rellotge amb el perifèric i80 del xip, a vint
   megahertz. **I dues trampes que costen un flash cadascuna**: el bus **no es deixa crear sense un
   `dc_gpio_num`** encara que el panell no tingui línia de comandament —és el GPIO46, el *chip select*
   de la LoRa, que el driver té alt sempre, que és el seu repòs—, i amb `lcd_cmd_bits` a vuit el driver
   envia **un byte d'ordre abans de cada transferència** que cauria al registre de desplaçament i faria
   lliscar la fila quatre píxels. Zero bits vol dir zero cicles d'ordre.
2. **L'alimentació**, que és del **TPS65185** (0x68) però la obre el **PCA9535** (0x20): `EP_MODE` **alt**,
   `EP_OE` alt, i després `WAKEUP`, `PWRUP` i `VCOM_CTRL`; el `POWER_GOOD` de l'expansor; el registre
   d'habilitació a `0x3F`; la **VCOM a 1560 mV** —el valor amb què surt de fàbrica aquesta placa, no els
   1600 del codi d'epdiy—; i el registre de *power good* a `0xFA`, que és l'única cosa que diu que el
   panell es pot pintar. **I la tercera trampa, que és la que va costar la primera llum** (0.190.34): el
   registre de configuració del PCA9535 diu quin pin és **entrada** amb un `1`, i la primera versió del
   HAL li passava la **negació** de la màscara de les entrades. Els cinc pins de l'alimentació
   (`IO1_0..IO1_5`) quedaven com a **entrades** i el `PWR_GOOD` (`IO1_6`) com a **sortida**: el TPS65185
   no es despertava mai, no contestava a `0x68` (`write to 68 failed`) i el pin de bo llegia zero per
   sempre, sense cap error que ho digués. Tres coses en queden: la màscara s'escriu tal com és
   (`0xC400`), **es llegeix de tornada** i es compara —un xip que contesta i no es queda la configuració
   és un error invisible des de fora—, i les portes es tanquen també quan l'alimentació falla a mitges.
   **I la quarta trampa** (0.190.35): el `EP_MODE`/`GMOD` ha d'anar **alt** mentre es pinta. `epd_board_v7`
   d'epdiy el deixa baix perquè és una altra placa; el firmware que aquesta porta de fàbrica —FastEPD,
   `EPDiyV7EinkPower`, `bbepPCA9535DigitalWrite(9, 1); // GMOD on`— el posa alt, i amb el GMOD baix el
   panell no pren els codis de dos bits de cada passada: la font puja, el registre de bo diu `fa`, les
   files surten pel bus (2,7 s de feina) i **la tinta no es mou gens**.
   **I dues més del mateix forat, que són les que van costar el segon i el tercer flash** (0.190.36): el
   `EP_STH` (GPIO41) **no és un pin quiet** —és el «començament horitzontal» i va al perifèric com a
   `cs_gpio_num`, polsat a cada fila, tal com fa `bbepWriteRow`—, i el **`CKV` ha de pujar abans de cada
   transferència**, perquè és el que avança la porta una línia. Amb el `STH` quiet i el `CKV` baix, el bus
   treballa 2,7 s per pintada i no hi ha ni un píxel que rebi el codi que li toca.
3. **La forma d'ona**, que és l'única part que no és codi d'aquest projecte: `t5s3/epd47_waveform.h`,
   la `u8GrayMatrix` de **FastEPD** (Apache-2.0, BitBank Software), que és la mateixa taula que porta
   el firmware de fàbrica de la placa perquè el seu exemple és `epd_board_v7` d'epdiy.

**I el preu de no tenir controlador, dit clar**: una actualització és **la forma d'ona sencera, trenta-
vuit passades** —una per fase, amb el `ROW_START` a l'inici de cada passada i el `LE` a cada fila—, o
sigui que refrescar una pàgina sencera costa **2,5 segons** i no mil·lisegons (mesurat a la placa: 125 µs
per fila, dels quals 96 són el cable a vint megahertz i la resta el perifèric). **El que sí que es pot
retallar, i ja es fa** (0.190.37): com que el nucli marca el rectangle que ha canviat, una pintada
escaneja **només fins a l'última fila marcada** —les files de sobre del rectangle surten amb el codi que
no fa res, perquè la porta s'ha de recórrer des de la primera línia, i les de sota no surten gens— i una
pintada sense res marcat no es gasta. O sigui que una banda estreta prop d'una vora costa una fracció del
que costa una pàgina.

**I les tres palanques de la velocitat** (0.190.38), que es poden provar totes tres juntes i cada una
sola:

1. **La forma d'ona curta**: `du`, `du4` i `a2` són de dues tintes i no necessiten les trenta-vuit
   fases del panell. `kFastPhases` en té sis —dues cap a la via contrària i quatre cap a la de destí,
   que és el que manté el fantasma a ratlla—, i **és d'aquest projecte i no del panell**, dit a
   `epd47_waveform.h`; el `gc16` del nucli, que sí que fa servir la taula del panell, és el que neteja
   el que les curtes deixen. La UI és tota `du` (el nucli només la puja a `gc16` quan la regió és set
   vuitens del vidre), o sigui que aquesta és la palanca que es nota.
2. **El rellotge del bus, en calent**: `set_bus_mhz` torna a obrir el perifèric amb el rellotge nou i deixa
   el quadre, el panell i la font on són. La comanda `panel bus <mhz>` del prompt ja hi era esperant-lo, o
   sigui que 20, 26, 32 i 40 MHz es proven en una sola sessió sense cap flash.
3. **La mesura**: cada pintada diu files, fases, mil·lisegons de cable, mil·lisegons de la resta i els
   megahertz, i amb això se sap quina de les tres ha guanyat.

**I la finestra, que és el que fa que un dígit no repinti una columna sencera** (0.190.40): el rectangle que el
nucli marca es tradueix a coordenades del vidre **senceres** —les quatre cantonades, perquè el gir de 270° inverteix
un eix— i una pintada només dona codi a les **columnes de dins** d'aquell rectangle; la resta de la fila surt amb el
codi que no fa res, i les files de fora no surten. Sense això un `du`, que és de dues tintes, empenyia totes les
nou-centes seixanta columnes de la banda de files cap a negre o blanc i s'enduia els grisos del que hi havia a la vora
—que és exactament el que es veia: pocs tons i tota una columna repintada per canviar un dígit—. El preu del que queda
és el de sempre en tinta: dins de la finestra, un `du` deixa dues tintes i el `gc16` del nucli és el que hi torna a
posar setze.

**I el motor de la diferència** (0.190.41), que és el que fa que una actualització parcial sigui parcial de debò: el
vidre guarda el **quadre que ja hi ha** —259 200 B més de PSRAM, i en sobraren set mega— i una pintada només dona codi
als píxels que han canviat, que és el `pPrevious` del FastEPD. `gc16` i `init` no s'hi apunten (passen per tot el
rectangle a propòsit, i són els que treuen el fantasma) i la primera pintada d'una arrencada tampoc (el vidre pot tenir
la imatge d'abans). **I la finestra s'encongeix al que de debò s'ha mogut**: el rectangle del nucli és el que ha
*dibuixat*, i una pàgina redibuixada sencera són 540 files per dos dígits; comparar els dos quadres fila a fila dona la
caixa del que no és igual, o sigui que el panell camina només fins a l'última fila que ha canviat i una pintada on no ha
canvat res no es gasta gens.

**I la quarta palanca, que és la que més ha valgut** (0.190.39): la mateixa pàgina sencera costa **2,67 s amb el
processador a 80 MHz i 1,2 s a 240**, perquè aquí el xip no espera res —converteix el quadre en els codis
del panell fila a fila i alimenta el i80 a cada fila— i el cable només són dotze microsegons d'una fila
de setanta-vuit. Aquell «en enviar dades al eink, 80 MHz» era cert en una placa **amb** controlador, que
pinta de la seva pròpia memòria. **Qui ho decideix és la placa i no el driver**: dues plaques poden portar
el mateix panell i el mateix driver i no costar el mateix, o sigui que la pregunta és `IPlatform::a_paint_is_work()`
—falsa per defecte, certa aquí— i la resta de plaques no canvien de comportament.

Aquesta placa continua sense animar res: el que hi ha és una actualització curta, no un vídeo.

**La trampa de debò d'aquesta placa, i és com la del Paper però al revés**: no té cap latch
d'alimentació —el corrent de la cel·la arriba al xip i prou— i l'única manera d'**apagar-la** és el bit
`BATFET_DIS` del **carregador** (BQ25896, registre 9, bit 0x20), que obre el transistor entre la cel·la
i la placa. És el que fa `LilyGoT5_Shutdown` al repositori del fabricant, i per això `can_power_off()`
és cert en aquesta placa i `poweroff` és una apagada de debò. **Amb el cable a dins no fa res**, o sigui
que una placa endollada que diu que s'ha apagat és una placa que no s'ha apagat.

**I «hi ha un cable» es pregunta al camp que és un estat i no al que és una mesura** (1.0.3, l'amo: *«La desconexió del USB no es
veu reflectit a la barra del T5S3 Pro, que sempre mostra l'icona del USB a la barra del sistema superior»*): la marca del port de la
barra sortia del bit 7 del **REG11**, que és el `VBUS_GD` del xip —correcte segons el full de dades i el driver de Linux— però que
viu dins del **registre de la conversió de VBUS**, i aquests registres **es queden amb l'última lectura** quan l'entrada desapareix
(el mateix fitxer ja ho deia del corrent de càrrega: *«the register keeps the last value»*). O sigui que la icona s'encenia amb el
primer cable —i la placa sempre s'arrenca amb el cable posat, que és com s'hi grava el firmware— i ja no s'apagava mai. La pregunta
ara és `VBUS_STAT` del **REG0B** (bits 7:5): `001` un amfitrió USB, `010` un adaptador, `000` cap entrada i `011` l'OTG —el xip
alimentant el port i no rebent-ne—, i qualsevol altre valor (el `0xFF` d'un bus que no té ningú a l'altra banda) **no és un cable**.
És el mateix camp que `charger()` ja tradueix, i el bolt de la figura només s'encén si hi ha entrada **i** el `CHRG_STAT` diu que
s'omple (docs/50, docs/95).

**I des de la 0.190.272 ho pregunta abans** (l'amo: *«aquesta versió no sembla fer-ho bé»*): `can_power_off()`
és fals amb un cable a dins i la seqüència de la baixada s'atura **abans de la primera tinta**, amb una línia
que diu per què. Sense això el bit s'escrivia, no passava res —el cable manté la placa encesa— i el nucli
cridava `kernel::shutdown()`: la placa es quedava **viva, muda i amb l'última imatge**, i només en sortia
amb el QON o traient el cable. És la regla que el fabricant té escrita al seu exemple de `shutdown` i a la
pantalla de la seva fàbrica: *«The shutdown function can only be used when the battery is connected alone,
and cannot be shut down when connected to USB.»*

**I el carregador es posa com el fabricant el posa, un cop a l'arrencada** (0.192.13, l'amo: *«La batería no carrrga mai al 100%,
perqué?»*). Fins ara només el **lèiem**: el xip carregava amb els valors que porta de fàbrica, i el seu firmware de fàbrica
(`examples/factory/main/main.cpp`, `bq25896_init`) el configura abans de deixar-lo treballar. El que fa `hold_the_power()` —el
ganxo que el nucli crida abans de qualsevol altra cosa— és aquesta mateixa llista, amb l'aritmètica de registres del seu driver
(`PowersBQ25896.tpp`) i **amb un defecte seu corregit**: el seu `setSysPowerDownVoltage` desplaça el registre sencer un bit a
l'esquerra i acaba encenent l'OTG; aquí el camp del rail del sistema es toca al seu lloc.

| registre | valor | per què |
|---|---|---|
| `REG00` | `EN_ILIM` fora, entrada **3250 mA** | el valor de sèrie és **500 mA** (comentari del fabricant) i el pin `ILIM` manava sobre el corrent de càrrega |
| `REG02` bit 6 | ADC continu engegat | *«To obtain voltage data, the ADC must be enabled first»*: sense això `VSYS`, `VBUS` i `IBAT` no s'actualitzen |
| `REG03` | rail del sistema **3300 mV** i `CHG_CONFIG` encesa | el rail no ha de caure per sota del que la placa necessita, i la càrrega ha d'estar encesa |
| `REG04` | càrrega ràpida **1024 mA** | 64 mA per pas; el sostre del xip és 3008 |
| `REG05` | pre-càrrega **64 mA** | el primer esglaó, que és el que el fabricant posa |
| `REG06` | tensió objectiu **4208 mV** | 16 mV per pas des de 3840; és la tensió d'aquesta cel·la |
| `REG07` bits 5:4 | watchdog **fora** | el seu `init()` el desactiva: amb el watchdog armat i ningú que el pentini, el xip es reinicia sol a mitja càrrega |

**I és el que fa que la cel·la arribi al 100 %**: el número de la barra és el `StateOfCharge()` del BQ27220, i aquest només declara
la cel·la plena (`FC` del seu `BatteryStatus`) quan veu la **caiguda de corrent** de la fi de la fase de tensió constant. Amb el
límit d'entrada de 500 mA i el `ILIM` manant, aquella cua s'arrossegava i el percentatge es quedava a 97 amb la cel·la ja a
4170 mV.

**I el primer que fa l'arrencada és desfer el que la dormida va subjectar** (0.192.15, el `idf_setup()` del fabricant: *«gpio_hold_dis(TOUCH_RST);
gpio_hold_dis(LORA_RST); gpio_deep_sleep_hold_dis();»*). La baixada subjecta el **reset del GT911 a zero** perquè el controlador no mengi
corrent mentre la placa dorm, i una retenció digital **sobreviu al reset del xip** (viu a la RAM del RTC): amb «wake on touch» apagat, cada
tornada d'un son es trobava el controlador **en reset** i el nostre driver no el sap fer arrencar —només li fa un pols a la línia
d'interrupció—, o sigui que el dit era mort fins al proper cicle de corrent. `T5Platform::hold_the_power()` desfà les dues retencions, fa el
pols del reset del tàctil (10 ms a zero i el xip arrenca) i deixa el LoRa a reset; el seu CS alt i el seu reset baix ja són als pins
tranquils de l'SD (`kSdQuietPins`), i el PCA9535 continua entrant amb la seva resistència de pujada.

**I una tornada d'un son que encara es trobava el vidre sense dit** (1.1.23, l'amo: *«Al tornar de deep sleep amb la placa T5S3 Pro no
sembla que el panell tàctic reaccioni»*). Amb «Wake on touch» apagat —el defecte d'aquesta placa— la baixada fa tres coses al
controlador: li envia el son per I2C (`0x8040 = 0x05`), li subjecta el reset a zero i deixa la seva línia com una **sortida a zero**.
Un xip **en reset no és un xip adormit**: no contesta la I2C i cap pols a la línia el treu d'allà, i el que el treu és el pols del seu
reset. La tornada en tenia quatre de febles, i les quatre són arreglades:

- **l'ordre del pany és el del fabricant**, `gpio_hold_dis` de cada pin i **després** `gpio_deep_sleep_hold_dis()` —el seu `idf_setup()`—;
  es feien al revés, i el pany global és el que congela la retenció de tots els pads;
- **el driver sap fer arrencar el seu xip** (1.1.23): `esp32_gt911` rep el pin del reset (GPIO9 aquí, cap a la Paper, on el reset no és
  un GPIO) i, quan el xip no contesta, fa **el pols del fabricant** —deu mil·lisegons a zero, el xip arrenca i **cinquanta** abans del
  primer byte del bus, que és el que espera el seu `begin()`—. Abans el driver només sabia fer un pols a la línia d'interrupció, i un
  controlador subjectat per una altra banda es quedava mut tota la sessió;
- **tres ocasions i no una** per trobar-lo després del pols del despert, vint mil·lisegons entre una i l'altra: la unitat d'aquesta
  placa de vegades triga més que els deu mil·lisegons que hi havia;
- **i un «no» no és per sempre**: la resposta de la primera sonda era la de la sessió, o sigui que un controlador que encara sortia del
  son quan l'arrencada li va preguntar costava el vidre fins al proper cicle de corrent. Ara es torna a preguntar, amb una segona entre
  intents i cinc intents com a molt, i el que es repeteix és el `probe` sencer (una configuració de 186 bytes) i no només el «qui hi ha»,
  perquè un xip que contesta abans de carregar el seu bloc és un vidre de 0×0 (0.192.33).

El que es llegeix al registre d'una tornada és, doncs, això: `the holds of the sleep are let go: the glass's reset (9) is 1 and its
line (3) is …` a la línia de l'arrencada, i —si el xip no va contestar a la primera— `the controller was out of reset and pulsed and it
answered at 0x5d`. Una tornada on el dit encara no hi sigui diu `no answer at 0x5d or 0x14` i el perfil del vidre, que és el que diu
si el que falta és el xip, el bus o el corrent (docs/50, docs/60, docs/95).

**I el comptador de coulombs també porta el seu model, i aquesta placa en portava un de dolent** (0.192.14). El `StateOfCharge()` del
BQ27220 no surt de la tensió: surt d'un model CEDV que viu al seu *data memory*, i la placa va arribar amb un model de **3000 mAh** en una
cel·la de **1500** — el registre del 25/11 deia `1136 of 3000 mAh of 3000` mentre la cel·la era a 4158 mV i la barra ensenyava **38 %**. El
fabricant escriu aquell model al seu firmware de fàbrica (`lib/BQ27220/bq27220_data_memory.c` i el seu `BQ27220::init()`), i el nostre codi
no hi havia escrit mai res.

Ara `T5Gauge::write_the_maker_profile()` hi posa **el seu perfil, xifra per xifra**: disseny i plena **1500 mAh**, EMF 3743,
C0/R0/T0/R1 149/867/4030/316, TC 9, C1 0, els onze `StartDOD`, els tres `EDV`, la banda morta del corrent a 1, el corrent de repòs a 1 mA,
`GaugingConfig` `0x0D31` i les dues `OperationConfig` `0x0C8C` i `0x4C`. Amb la seva seqüència: número de xip (`0x0220`, o no es toca res),
**unseal** (`0x0414`/`0x3672`), **comparar**, i només si no hi quadra → **reset** → accés complet (`0xFFFF`) → `0x0090` (mode de
configuració) → els vint-i-vuit paràmetres amb la seva suma de control a `0x60`/`0x61` → `0x0091` (sortir reiniciant) → **seal** (`0x0030`).
**Si el perfil ja hi és no s'escriu res**, i el que ha quedat es comprova tornant-lo a llegir: `the gauge took the maker's profile…` o
`the gauge did not take the maker's profile: N setting(s) are still its own`.

**I la baixada d'aquesta placa té tres coses més que la del xip** (0.190.272), que són les que el seu
`ui_sleep()` fa a mà i que aquí no es feien: la **llum del vidre a zero** abans que els pads perdin el seu
estat; els **rails del panell avall** (`Epd47::rest()`) —després de pintar la imatge del son el TPS65185 es
quedava encesa tota la dormida, perquè el torn dels dos segons que els baixa ja no torna a córrer, i la
imatge es queda igual perquè la tinta és pigment—; i els **dos resets subjectats** amb `gpio_hold_en` i
`gpio_deep_sleep_hold_en()` (tàctil a **GPIO9** i LoRa a **GPIO1**), perquè en un son profund el domini
digital s'apaga i un pad flotant no és cap decisió. **La baixada d'una alarma no hi passa** (`keep_the_panel`,
0.190.19): allà el que s'ha de trobar el següent despert és exactament la imatge que hi ha.

**El que aquesta placa comparteix amb el Paper i no s'ha escrit dues vegades**: el GT911 (el mateix
controlador, altres pins: `INT` 3 i `RST` 9) i el rellotge —el **PCF8563 és el xip que el BM8563
clona**, o sigui que el driver de `lib/hal_esp32/bm8563.cpp` el llegeix i l'escriu sense una línia de
més—. **I les portes del son** (0.190.29, i 0.190.102 pel que fa a la tecla): la línia del PCF85063 (GPIO2) i la del tàctil (GPIO3),
armades amb **`ext1` en el mode «qualsevol baixa»**, que és el que aquest xip té i l'ESP32 no —els seus dos modes són «tots baixos»,
que demanaria les dues alhora, i «qualsevol alt», que és l'estat de repòs de les dues línies—. O sigui que aquí una placa adormida
torna **amb un dit a sobre del vidre** o amb l'alarma del rellotge, i `power.caps().wake` ho diu: `timer, clock, glass`.

**I la tecla que torna d'un son profund és el BOOT, que és el que arma el fabricant** (0.190.108, l'amo: *«El botó fisic no desperta de
deepsleep. Revisa els exemples del fabricant»*). El seu `ui_sleep()` acaba amb `esp_sleep_enable_ext0_wakeup(BOARD_BOOT_BTN, 0)` —**GPIO0, nivell
baix**— i porta **comentada** la línia que hauria armat el botó de l'expansor (`// esp_sleep_enable_ext1_wakeup((1UL << KEY_BTN), ...)`),
perquè aquesta línia és `PCA_INT` a **GPIO38** i a l'S3 només els GPIO 0–21 són de l'RTC (`SOC_GPIO_SUPPORT_DEEPSLEEP_WAKEUP` no hi és): el
botó `S3` **no pot** despertar un son profund en aquesta placa, i per això el fabricant arma el BOOT. Aquest projecte fa el mateix: el BOOT
entra a l'`ext1` amb el rellotge i —si «Wake on touch» ho diu— el vidre. **El preu, i és de maquinari**: despertar és un *reset*, i en un reset
el xip mira els *strapping*; si el BOOT encara és premut quan el xip els llegeix, arrenca en **mode de descàrrega de la ROM** (pantalla quieta,
consola muda). Un toc curt no hi cau; una premuda llarga sí, i és el que li passa també al firmware del fabricant. **I el que no comparteix** (amb el Paper): la bateria, que aquí no és un divisor en un ADC sinó dos
xips que parlen; i el despertar, perquè aquí no hi ha cap latch d'alimentació com el GPIO2 del Paper (`deep_powers_off()` és fals: el
corrent no se'n va, el xip dorm i la cel·la el manté).

**El mapa de pins és el del fabricant** (`docs/pinmap.md` del repositori de la placa) i aquest projecte
no l'inventa: I2C 39/40, panell `CKH` 4 i `D0..D7` 5-8 i 15-18, `STV` 45, `CKV` 48, `STH` 41, `LE` 42,
targeta `CS` 12 `SCK` 14 `MOSI` 13 `MISO` 21, tàctil `INT` 3 `RST` 9, `PCA_INT` 38, `RTC_INT` 2,
`BL_EN` 11.

**I el flaix es llegeix en QIO, com el llegeix el fabricant** (0.190.99): la seva taula de configuració diu *Flash Mode QIO 80MHZ* i el
seu build d'Arduino el porta al paquet `qio_opi`; el nostre entorn d'ESP-IDF naixia en **DIO** —dos bits per rellotge en lloc de quatre—,
perquè PlatformIO força `dio` a la capçalera de les imatges i el símbol del `sdkconfig` era el defecte de la IDF. Amb
`CONFIG_ESPTOOLPY_FLASHMODE_QIO=y` el **bootloader** posa el xip en QIO a l'arrencada (`bootloader_enable_qio_mode`, que només es compila
amb aquest símbol), i des d'allà tot el codi i les dades que arriben del flaix viatgen al doble d'ample. La capçalera de la imatge segueix
dient `dio` —és el que la plataforma escriu i el que fa que la ROM carregui el bootloader sense sorpreses—, i el que mana a partir d'aquell
moment és el que el bootloader configura. A la placa es veu a la seva pròpia línia: `SPI Mode : QIO`.

**I el botó és un, i no és cap pin del xip** (0.190.104, l'amo: *«la S3 de l'expansor és el botó de debò; el BOOT només serveix per al
mode de descàrrega»*). El que una persona prem en aquesta placa penja del **PCA9535** (`IO1_2`, al costat de `POWER_GOOD` i de la
interrupció de la font) i la HAL el llegeix pel bus, o sigui que el sistema en declara **una** tecla i no dues. **I el descriptor diu on
és de veritat** —el mateix vocabulari que el dial del Paper: una cara de la caixa i un lloc dins d'aquella cara—: *«el botó físic de
veritat que té la placa, està físicament a la cara dreta, a 1/3 d'alçada comptant des de baix»*, o sigui `kRight` i el lloc de baix
(0.190.104). Serveix per a dues coses que no són la pintada: una app dona una funció a una posició (`button.list()`) i l'emulador posa la
columna de tecles **a la dreta de la pàgina** en lloc d'una fila a sota, que és el que deia el `kTop` anterior (docs/30, docs/85).

**I el BOOT (GPIO0) no és una tecla del sistema**: és el pin que el xip mira en arrencar per entrar al **mode de descàrrega** —prémer-lo
mentre s'endolla el cable deixa la placa esperant un flaix i no arrencant— i segueix sent una porta de la **becaina**, que no reinicia
res (docs/50, docs/60). El wiki de la placa havia llistat l'`IO48` com a botó per herència d'altres plaques d'aquesta casa; al mapa del
fabricant (`H752-01`) l'`IO48` és **`EP_CKV`**, el rellotge de files del panell —el que aquest projecte genera amb el RMT a tretze
microsegons per fila—, o sigui que un botó allà no hi cap.

**I aquest panell es renta sencer a cada arrencada** (0.192.10, l'amo: *«Que aquest model SEMPRE al boot netegi la pantalla amb splash
hide (que neteja al màxim)»*): l'ED047TC1 guarda el fantasma del que mostrava, i el dibuix d'un son o la pàgina d'un run que s'ha acabat
són tinta que no és de ningú. La placa ho declara amb la capacitat `kCapWashAtBoot` —al costat de `kCapDisplay`, quan el panell contesta—
i el nucli hi fa un `splash::hide()` (un `gc16` del vidre sencer) com a primera tinta de l'arrencada, **abans** de la targeta del boot, de
les alarmes, de la shell i de la pàgina de la persona. El Paper i els ATOM no la declaren (docs/30, docs/60, docs/85).

**I no es renta quan el que ha tornat és una alarma** (0.192.37, l'amo: *«quan arrenca del deep sleep per alarma i torna a dormir ... la
pantalla es queda en blanc perqué et vaig dir que netegessis al tornar del deepSleep... Fes-ho només en cas de despertar per l'usuari
(botó power, reset o panell táctil si està habilitat). Si es un despertar per alarma no toquis el panell fins que l'app et demani posar-se
en primer pla»*). Un despert per una alarma que no demana el primer pla **no torna a pintar res** —el vidre dorm (`display::present`
descarta les pintades) i la placa baixa amb la imatge del son— i el rentat de l'arrencada és una passada del vidre sencer que **esborra
justament aquella imatge**: el panell es quedava **en blanc** fins que algú l'encenia, que és el contrari del que aquest camí existeix per
fer. O sigui que la condició és `kCapWashAtBoot` **i** un vidre despert, i el rentat es paga quan hi ha algú (una tecla, el botó, el dit si
el commutador el té armat, un reinici) o quan **una pàgina ve al davant** —això últim amb el mateix `splash::hide` de `shell::run_app`, que
no es toca—; i `splash::wash()` també ho pregunta pel seu compte, que és l'única porta que pinta el vidre sencer. Les dues línies del
registre ho diuen: `this board cleans the whole paper and there is somebody in front: splash hide, …` o `the glass stays asleep: this run
came back for an alarm, and the first page that needs it washes it whole` (docs/30, docs/60).

**I el rentat ha de baixar al panell, que és una altra cosa** (0.192.11, l'amo: *«ENCARA VEIG LA IMATGE D'SLEEP SOTA EL GRID DEL HOME»*): la
primera versió d'això rentava el *buffer* i no el vidre. `epd_hl_init` posa **els dos** buffers de l'estat d'alt nivell d'epdiy a `0xFF` —el que
diu «què hi ha al vidre» neix blanc a cada arrencada, perquè un xip que torna d'un son no ho pot saber— i `epd_hl_update_area` **compara** i no
envia res si no hi ha diferència: `clear(15)` + `gc16` sobre el dibuix del son és blanc contra blanc, zero píxels, i el registre dient que
s'havia rentat. El que esborra de debò és **el cicle del propi panell** (`epd_clear()`: tres voltes de negre i blanc a tot el vidre, amb el
temps de la forma d'ona i cap buffer pel mig), i és el que fa `ISurface::wash_the_glass()` en aquesta placa; la resta de vidres hereten el
`clear(15)`+`gc16` de sempre (docs/30, docs/95).

**I hi ha un segon botó, i no és cap botó** (0.190.110, l'amo: *«Farem un botó virtual (no s'ha de dibuxar res), per el sistema serà com un botó
físic qualsevol (definexi-lo com a tal) però en realitat serà un toc en aquesta zona del panell tàctil, sota el panell hi ha un cercle que sembla
ser un botó tàctil, i es fals... S'exposarà al sistema com a 2on botó, es al frontal, just sota la pantalla eink, centrat horitzontalment, com un
botó d'iphone. Farà de "back"»*). La caixa té un **cercle** mòuldejat sota el vidre que no és cap botó: prémer-lo és tocar el panell amb la punta
del dit, i el que el sistema en fa és **una tecla de debò** —cara `front`, lloc `centre`, `kSimple`, sola— que es declara com les altres i que
`button.list()` ensenya com qualsevol altra. La zona és la **franja de baix del sistema** —vint files des de la 0.190.288, l'alçada de la barra
de baix— i **només el centre**: 120 × 20 px, o sigui que la resta de la franja és de la franja i un dit que hi cau fora del mig no prem res. El
cercle és petit i un polze no, i una zona de la mida del cercle seria un botó que funciona de vegades, però una zona de vuitanta files es menjava
l'últim control de la pàgina (l'amo: *«ara fes que el software button tingui l'alçada d'aquella barra, però només el centre»*). **El contacte és del sistema des del primer marc** —la pàgina no en
rep ni el toc ni el gest, i el que hi hagi dibuixat a sota del cercle no s'ha de prémer— i actua **quan el dit s'aixeca**: una premuda curta és
el **camí de tornada** (el mateix que tres pulsacions del dial: enrere una vista, o tancar l'app i tornar a la pàgina que la va demanar), un
dit que camina més de setze píxels no és cap premuda, i una premuda llarga és un `long` que sent l'app (docs/30, docs/45, docs/50).

**I el commutador és a `Settings → Input`** (`cfg.software_button`, `cfg swbutton on|off`, `button.software()` per a qui ho ha de preguntar).
Apagat, aquella franja torna a ser de la pàgina com qualsevol tros de vidre. **Les altres caixes no el tenen**: la Paper té el mateix GT911 i cap
cercle allà, o sigui que la placa ho diu (`a_button_under_the_glass`) i la fila dels ajustos només surt on hi ha el cercle. **I no pot despertar
la placa**: el panell tàctil només hi és quan la placa és desperta, i per això hi ha *Wake on touch* a la pestanya Battery, que és tot el vidre
(docs/30, docs/50, docs/60).

**I les tecles no són per a la pàgina** (0.190.103, l'amo: *«en aquesta placa només tenim un botó físic real, no serveix per el focus. En
aquesta placa no hi ha opció a focus per botons»*). El Paper té un dial de tres tecles que camina el cercle i la del mig prem el control
que el té; aquí hi ha **un botó sol**, el de l'expansor, que no està fet per moure's per una pàgina. O sigui que la placa contesta que no a `keys_are_for_the_page`, i cada pulsació va a l'app com anava abans que hi
hagués un cercle; el cercle es mou amb el dit, i les **tres pulsacions que tanquen l'app** continuen comptant-se perquè es compten abans
de la cua, que és el que impedeix que una app es tanqui la seva pròpia porta (docs/30, docs/90).

**I l'expansor té línia d'interrupció pròpia** (`PCA_INT`, GPIO38), que és el que fa que el botó es pugui preguntar sense preguntar
res: el PCA9535 la baixa quan **qualsevol** de les seves entrades es mou i **la deixa baixa fins que algú llegeix els ports d'entrada**,
o sigui que la línia no és un pols sinó un estat —«l'expansor té novetats»— i es llegeix amb un registre, sense bus pel mig. El driver
només toca l'I²C quan la línia és baixa, amb una lectura de fons cada dos-cents mil·lisegons, perquè un botó que només funciona quan una
interrupció arriba és un botó que deixa de funcionar en silenci.

**I en aquell pin no hi ha cap gestor d'interrupció d'aquest projecte, i no n'hi pot haver** (0.190.99): el `epd_board_v7` d'epdiy ja
n'hi té un d'enganxat —`gpio_isr_handler_add(GPIO_NUM_38, interrupt_handler, …)`, que aixeca un `interrupt_done` que **ningú no llegeix
mai**— i el servei d'interrupcions del xip accepta **un sol gestor per pin**. Tocar-lo seria trencar el panell o no rebre res; i no cal:
el nivell de la línia ja diu tot el que l'ISR hauria de dir.

**I la mateixa línia és una porta del son lleuger** i no del profund: GPIO38 no és una RTC GPIO —les de l'S3 són 0–21—, i el son
profund només escolta aquelles. És el quart lloc d'`arm_wake`, amb el mateix desat i restauració del tipus d'interrupció que les altres
tres, o sigui que prémer `S3` treu la placa d'una becaina com la tecla BOOT (docs/60).

**I la retroil·luminació és una `ILed`** (0.190.99, l'amo: *«tenim interficie per leds a lunokOS, ja saps com fer-ho»*): GPIO11 va a
l'`EN` de l'elevador PT4103B23F, que regula la llum de fons del vidre amb un PWM. La interfície d'`ILed` parla de colors i aquesta placa
té **una llum blanca**, o sigui que el color d'una app es converteix en una intensitat amb el pes de l'ull (0,299 del vermell, 0,587 del
verd i 0,114 del blau): `led.fill(255, 255, 255)` és el màxim, `fill(0, 0, 0)` és apagada, i cap app no ha d'aprendre una segona API per
demanar el mateix. El PWM és d'**un quilohertz**, que és el que el full de l'PT4103 demana —l'app de fàbrica del fabricant la mou amb
`analogWrite`, als mateixos 0–255—, i neix **apagada** perquè així neix la del fabricant: la llum de fons és corrent que ningú no ha
demanat fins que una app o una persona la demana. **I els efectes del sistema no la toquen** (0.190.112, l'amo: *«Al iniciar una placa amb led es fa lo del SOS per errors i la respiració... No
la facis en aquesta placa, al declarar-se backlight no es toca a primeres»*). The breath of the boot and the SOS of a failure are a **language**,
and a light the board declares as a **backlight** has no language to speak with: it illuminates what is painted and nothing else. O sigui que en
aquesta placa no hi ha respir a l'arrencada, ni SOS quan una línia del registre és un error, ni parpelleig de la ràdio, ni light-show de
l'alarma: el que hi ha en encendre's és el **nivell que una persona ha triat** i res més. La porta és una sola —`system_now`, que és qui decideix
si la placa diu alguna cosa— i `note()` i `set_state()` s'hi afegeixen per no gastar ni els fotogrames (docs/30, docs/50).

**I la llum d'aquesta placa és una *backlight*, i ho diu** (0.190.106, l'amo: *«Els leds es poden declarar com a "backlight", així el sistema
pot identificar quin led usar-lo per il·luminar la pantalla. El led d'aquesta placa es un backlight»*). `ILed` té un **paper**: `light` —una
llum que diu coses, que és el que són les del ATOM, el Matrix i el T-Koala i el que val per defecte— i `backlight` —la llum que il·lumina el
vidre i no diu res—. Aquesta placa respon `backlight`, o sigui que el sistema sap que la seva única llum és la del panell, i el que en fa és
**deixar-la al nivell que una persona ha triat** quan no ha de dir res: els efectes del sistema i el color d'una app hi manen mentre duren i
en acabar-s'hi es torna al nivell, no al negre (docs/30, docs/50).

**And that is what the `kCapLed` capability could not say** (0.190.106): before this the board advertised a light and nothing more, o sigui que
the row *Use backlight* of the System tab could not exist —a board with a status LED and a board with a backlight were the same thing— i la
pàgina dels ajustos ensenya el commutador i el desplegable **deshabilitats** quan la placa no en té cap, que és el que l'amo va demanar
(docs/30, docs/45).

**I la llum s'apaga sola quan ningú no mira** (0.190.118, l'amo: *«Afegeix a Settings->System->sota el selector de % de backlight unaltre Toggle
"Dim when idle" igual que el Sleep when idle o el Lock the screen. Aquest en 1 minut que no es toqui l apantalla el backlight s'apaga i es torna a
encendre quan toquen el panell»*). El commutador *Dim when idle* (`cfg.dim_when_idle`, `dimidle` a la NVS, **encès de sèrie**) és a la pestanya
System, sota el nivell, i el que governa és `led::dim_when_idle`, que es pregunta cada torn: amb *Use backlight* encès i un minut de quietud
—`power::quiet_ms()`, el comptador únic d'aquesta casa, el mateix que fa saltar el bloqueig i el son—, el vidre es pinta de negre **sense
tocar el nivell triat**, que és el que torna. Com que el comptador és el de tothom, qualsevol cosa que compti com una persona —un dit, una tecla,
un byte de consola— el desfà; i una pàgina que pinta (un color, un efecte, una nota, la ràdio, un moment del sistema) **mana més que el
commutador**: el dim s'aparta i la llum es queda com la tenia. **El primer toc només encén**: `led::wake_the_light()` diu al tàctil que el negre
era d'aquest mòdul, i aquell contacte es queda en `kNobodys` —ni la pàgina, ni la barra, ni el botó de sota el vidre el senten— perquè el que hi
ha sota un vidre fosc no s'ha vist i prémer a cegues no és prémer. Apagar el commutador amb el vidre fosc el torna a encendre a l'instant, i una
placa sense cap llum declarada com a retroil·luminació l'accepta i no en fa res (docs/30, docs/50).

**I el deure és una recta, i s'hi queda** (0.190.102, l'amo: *«lo del led ha estat una mala idea, deixa'l com abans»*). Entre la
0.190.100 i la 0.190.101 hi va haver una **corba de la percepció** (gamma 2,2 sobre dotze bits, amb el terra de l'elevador i el motor de
*fade* del `ledc` per suavitzar els graons) i el veredicte de la placa és que **no era millor**: feia els mateixos salts i la llum
s'apagava abans, o sigui que es llegeix pitjor una llum que no fa el que el número diu. El que hi ha és el de sempre i és el que es queda:
el color que una app demana convertit en **una intensitat** pel pes de l'ull, i un deure **lineal de vuit bits** a un quilohertz. La lliçó
apuntada: el que es veu a bots en una llum de fons **no és el PWM** sinó els graons del nivell que demana el nucli, i això no es tapa amb
una corba al driver (docs/30, docs/50).


**I les dues unitats dels bytes, que és el que tallava la banda** (0.190.43): el quadre del vidre és de quatre bits per
píxel —un byte seu són **dos** píxels— i la fila que surt pel bus és de dos bits per píxel —un byte seu en són
**quatre**—. La finestra es convertia de columnes a bytes dividint sempre per dos, o sigui que cada pintada donava codi
al doble d'ample i desplaçada: la banda del sistema quedava tallada a l'esquerra i el rentat de l'splash començava vint
columnes enllà. La comparació amb el quadre anterior va en bytes del quadre, la fila del bus en bytes de la fila, i cada
una té el seu factor.

**I la taula parla des de blanc, i això s'havia de complir** (0.190.42): `u8GrayMatrix` és «des de blanc» —la
nota del fabricant diu *from white (15) to each gray*— i aplicar-la sobre un píxel que no és blanc és un píxel que
acaba on no toca. Cada píxel que s'ha de moure passa ara per **vuit passades cap al blanc** abans de la taula (el
mateix codi que el nivell 0 gasta per anar de blanc a negre), i el que es veia com a pocs tons desapareix. El preu és
un 20 % de passades en els modes de qualitat; els `du`, que ja comencen amb dues passades cap al blanc, no el paguen.
**I el rentat de l'splash demanava dues tintes**: `splash::hide()` feia un `a2` sobre tota la pàgina, i un mode de dues
tintes és parcial —sobre una foto només s'hi empenyen els foscos i els clars queden a mig esborrar—; des d'aquí demanava
`gld16`, i **des de la 0.192.1 demana `gc16` com tota la resta del fitxer** (vegeu «Tot splash neteja el paper sencer»).

**I el que de debò hi havia de ser: el codi del fabricant, no el meu** (0.190.55). Entre la 0.190.46 i la
0.190.54 aquesta fitxa va acumular una sèrie de números que eren invents meus —una finestra de porta comptada a
mà, un camí de blanc a negre de tretze microsegons i mig, «passades» en lloc de temps, una trama de 2×2— i
l'amo ho va tallar amb raó: *«el codi d'exemple de LilyGO fa la feina i la fa bé... vols fer el favor de
copiar el que fan ells?»*. El que fan ells és, exactament:

1. **La seva taula**: `u8_103Grays` del seu `examples/FastEPD/grayscale_test`, setze nivells per **divuit
   passades**, instal·lada amb `setCustomMatrix()` («determines how the shades of gray look in 4-bpp mode»).
   És a `t5s3/epd47_waveform.h` **sense una xifra tocada**, amb l'atribució de FastEPD (BitBank Software,
   Apache 2.0). Dins de cada fila hi ha les **dues tintes** —`1` cap al negre i `2` cap al blanc—, que és el
   que separa setze nivells amb divuit escombrades.
2. **La seva seqüència de fila** (`bbepWriteRow`): `ROW_STEP` —`CKV` baix i pols de `LE`— i tot seguit
   **`CKV` alt per a tota la transferència**, no una finestra comptada; el que tanca la porta és el pols de la
   fila següent. La finestra que hi vaig posar jo a la 0.190.48 és, literalment, la que em menjava el
   contrast i em va fer buscar set formes d'ona diferents durant sis versions.
3. **El seu rellotge**: vint-i-sis megahertz i mig (`initPanel(BB_PANEL_EPDIY_V7, 26666666)`), no els vint de
   la taula del panell.
4. **El seu repòs entre passades**: 230 µs, i una passada de codi neutral al final per descarregar els
   drivers del panell.

Les comandes `panel gate` i `panel road` **no hi són**: eren palanques sobre un mecanisme que no era el bo.

**I les dues coses que encara faltaven del seu codi** (0.190.56). Amb la seva matriu, `panel bars` feia escala però
amb colors intercalats i el dibuix sortia *«massa fosc»*. Totes dues són a `bbepFullUpdate`:

1. **La neteja va abans de la taula.** El seu `fullUpdate()` és `CLEAR_SLOW` per defecte: quatre passades cap al
   negre, vuit cap al blanc, quatre cap al negre, vuit cap al blanc i una de neutra —**la pàgina queda blanca**— i
   només llavors les divuit passades de la matriu. La matriu compta des d'un paper blanc; sense la neteja, el que hi
   hagués al vidre es queda a sota. És el que fa que la finestra que neteja (`kInit`, `kGc16`) sigui lenta i la
   parcial no: 25 passades més.
2. **La porta de la fila, que era oberta massa estona.** Ells tanquen la porta amb el `ROW_STEP` de la fila següent i
   fabriquen la fila amb la porta encara oberta. Aquí la fabricació llegia el quadre de la PSRAM byte a byte i hi
   passava **setanta microsegons**, o sigui que la porta quedava oberta vuit vegades més que la línia del panell i la
   tinta rebia vuit vegades més càrrega per passada —que és exactament el que feia que la seva matriu de divuit
   passades saturessin als quatre colors. Ara la porta es tanca **abans** de fabricar la fila, i la fila es fabrica
   amb dos miralls de 256 entrades com els seus (`pGrayUpper`/`pGrayLower`), no amb quatre cerques per byte.

**I la forma d'ona del fabricant sí, la seva durada no** (0.190.57). La matriu de deu polzades del seu
`grayscale_test` (`u8_103Grays`) donava setze barres però *«no en l'ordre correcte, amb colors repetits en
dues columnes i tres o quatre barres negres a l'esquerra»*: era la taula d'un altre panell. El que sí que
comparteixen tots dos vidres és l'**estructura**, i és la del mode de setze grisos del panell
(`epd_wp_epdiy_ED047TC1_16_0`):

- **quinze passades**, i cada nivell rep una empenta cap al negre **mentre li calgui** —el 0 les quinze, el
  15 cap, el 14 una—, sense cap empenta de tornada;
- **i el compte es fa des d'un paper blanc**: la seva taula només dona codi al píxel que ve del blanc, i per
  això el firmware que la fa servir neteja el vidre abans (`epd_clear()` abans de `MODE_GC16`).

El que **no** es pot copiar és quant dura cada empenta, perquè aquest vidre es mou unes set vegades més de
pressa: amb la porta oberta tota la transferència —la seva manera— satura a la segona passada i la pàgina
queda en tres colors. Amb la porta comptada, els tretze microsegons i mig del camí es reparteixen en
**quinze empentes de nou-cents nanosegons** i en surten setze esglaons. `panel gate <us>` (amb coma) mou la
finor; el sostre és el camí sencer.

**I el driver propi, fora: aquest vidre el porta epdiy** (0.190.59). Després de set versions perseguint setze
grisos amb un bucle de software, l'amo ho va tallar: *«integra la llibreria i abandona el driver propi»*. I té
raó, perquè el que faltava no era un número sinó una peça sencera: el seu `lib/epdiy` 2.0.0 és el driver que
el firmware de fàbrica fa servir, i porta coses que un bucle no pot donar —

- el **bus LCD** enviant el fotograma i el **`CKV` generat per RMT**, amb la línia de dotze microsegons i la
  porta oberta sis (la meitat), que és el que la tinta espera;
- la forma d'ona com a **matriu de transició 16×16** triada per **temperatura**, no una taula de destí;
- la **neteja** (`MODE_GC16` renta) i la diferència (`MODE_GL16` no renta), que és el que fa que una pàgina
  cremada i una hora que canvia no costin el mateix.

El que queda del nostre costat és **la pàgina i prou**: el mapa entre la pàgina i el vidre de
960 × 540 —**els quatre girs des de la 0.190.281**: un quart de volta dona la pàgina vertical de 540 × 960 de sempre i cap
volta el vidre mateix, 960 × 540, que és el que demana el teclat de `btkbd` per tenir les tecles del doble d'amples—, el
nivell d'un píxel, el rectangle que ha canviat, i la traducció de les quatre qualitats del nucli
als seus modes (`kGc16`/`kInit` → `MODE_GC16`, `kGl16`/`kGlr16`/`kGld16` → `MODE_GL16`, `kDu`/`kDu4`/`kA2` →
`MODE_DU`). Les palanques `panel gate` i `panel bus` ja no existeixen: el rellotge i la porta són del seu
`epd_board_v7` i el prompt ho diu.

**I la llicència, dita clar**: epdiy és **LGPL-3** i viatja amb el seu `LICENSE` a `lib/epdiy/`, sense una
línia tocada. No és codi d'aquest projecte i no s'ha de presentar com a tal.

**I què és aquesta revisió de la placa, segons el fabricant** (0.190.80, el seu wiki): la fulla del producte diu que
**la versió `H752-01` —la que tenim— afegeix el *refresc parcial* i la *VCOM ajustable***, que són precisament les dues
coses que aquesta fitxa ha hagut de descobrir picant: la finestra d'epdiy (`epd_hl_update_area`) i el `panel vcom <mv>`.
També confirma el que ja hi és: `qio_opi` (flash QIO 80 MHz i PSRAM OPI), USB en mode *Hardware CDC and JTAG*, el nucli i
els events al nucli 1, i el mapa de pins exacte. **Dues coses del wiki no es poden prendre al peu de la lletra**: la
llista de botons diu `RST + BOOT + IO48 + PWR`, i **IO48 és el `CKV` del panell** (el mapa de pins del repositori i el
seu propi `epd_board_v7` ho diuen), o sigui que és una llista heretada de la revisió anterior; i l'esquema de particions
de l'IDE és de 3 MB d'app i 9,9 MB de FAT, mentre que aquest projecte en fa 4 i 11,9 de LittleFS a propòsit (docs/70).

**I el voltant de la pintada, que és el que faltava copiar** (0.190.60). El panell que inicialitzen —`epd_board_v7`,
`ED047TC1`, `EPD_LUT_64K`, la forma d'ona de sèrie, i `EPD_ROT_INVERTED_PORTRAIT` com a gir— és exactament el que ja hi
ha, i el gir és el mateix mapa de pàgina que fa aquest fitxer. El que faltava és el que fan **al voltant**:

- el seu `screen_update()` de fàbrica és `epd_poweron()` → `epd_hl_update_screen(&hl, MODE_GL16, epd_ambient_temperature())`
  → `epd_poweroff()`: **les tensions no es queden enceses** entre dues hores;
- l'exemple dels setze grisos fa **`epd_clear()` abans** de `MODE_GC16`, i és el que posa el paper blanc que la taula suposa;
- la **VCOM** és 1560 mV a la seva NVS i **ajustable des del seu menú de fàbrica** (0 a 5,1 V, passos de 10 mV): és un
  número per unitat, i per això `panel vcom <mv>` l'exposa.

**I la taula de conversió d'un kilobyte i no de 64** (0.200.73, l'amo: *«l'app Moonlight tampoc pot: no room for the download
task»*). `epd_init` demanava `EPD_LUT_64K` a l'ESP32-S3 i **epdiy no la fa servir**: `epd_hl_update_area` pinta una imatge de
diferències (`MODE_PACKING_1PPB_DIFFERENCE`), i per a aquell mode `calculate_lut` crida `waveform_lut_S3_VE` —que escriu **256
entrades de quatre bytes, 1 024 B**— i `get_lut_function` torna `calc_epd_input_1ppB_1k_S3_VE`, que llegeix aquells 1 024 B. La
llibreria ho diu ella mateixa: *«Using optimized vector implementation on the ESP32-S3, only 1k of %d LUT in use!»*
(`lib/epdiy/src/render.c:162`). O sigui que els 64 KiB que es demanaven eren **seixanta-tres kilobytes de RAM interna que no llegia
ningú**, en la placa on la RAM interna és justament el que falta. Amb `EPD_LUT_1K` el camí de pintar és el mateix codi i la placa
recupera 63 KiB: el registre que deia `no room for the download task (18247 B free)` passa a tenir de sobres per a la tasca de
10 KB de la descàrrega (docs/75, docs/95).

**I el TPS65185, revisat sencer** (0.190.285). El valor és **1560 mV** i és **el mateix que fan servir els dos exemples del
fabricant** (`display_bw_cycle` i `display_test`, tots dos amb `epd_set_vcom(1560)`, `epd_board_v7`, `ED047TC1`,
`EPD_LUT_64K`, `Wire.begin(39, 40)` i `EPD_ROT_INVERTED_PORTRAIT`). El camí complet: `set_vcom` només **guarda** el número
a l'estat d'epdiy, i qui l'escriu al xip és `epd_board_poweron` a cada encesa —`VCOM2` (`0x04`) amb el bit de dalt i `VCOM1`
(`0x03`) amb els vuit de baix, o sigui `0x00` i `0x9C` per als 156 passos de 10 mV—, després de `ENABLE = 0x3F` i abans de
comprovar el `PG`. Tres coses s'han arreglat aquí:

- **l'espera del `POWER_GOOD` té sostre** (`lib/epdiy/src/board/epd_board_v7.c`): el bucle d'epdiy no tenia temps límit **ni
  cedia el torn** (`while (!(… & PWRGOOD)) {}`), o sigui que un rail que no puja era una placa penjada dins d'una pintada i
  sense cap línia al log —ni el gos de la tasca inactiva podia córrer per dir-ho—. Mig segon, com el del `PG` del costat, i
  el que no hi és es diu (`TPS65185 did not raise POWER_GOOD`) i la pintada segueix sense ell;
- **`panel vcom <mv>` deixa els rails com estaven**: la VCOM només arriba al xip quan les tensions són amunt, o sigui que la
  comanda les baixa, escriu i les torna a pujar — i fins ara **es quedaven enceses** encara que el vidre estigués dormint,
  que és exactament el que el driver promet no fer. Ara es recorda si eren amunt, i el log ho diu («… and the rails are
  up/down»);
- **el número és en un sol lloc** (`kVcomMillivolts` al costat de `vcom_mv_`): la constant del `.cpp` no la llegia ningú i el
  valor de debò era el membre del header, o sigui dues veritats per a la mateixa xifra.

**I el rentat del vidre sencer, fora** (0.190.82). La 0.190.60 va copiar el `epd_clear()` de l'exemple de setze
grisos sense mirar què fa: neteja **tot el vidre**, i després es repintava només la finestra marcada — o sigui que cada
pintada que netejava es pagava com una pantalla sencera (vint-i-cinc passades) i deixava blanc tot el que quedava fora.
L'amo ho va veure de seguida: *«el redibuixat al T5S3 és un desastre, tota pantalla sencera, lentíssim»*. **I no calia**:
el `MODE_GC16` d'aquest panell és una matriu de transició **16 × 16** —cada nivell té codi per a cada nivell de sortida,
comprovat als 38 fotogrames de `epd_wp_ED047TC2_2_9_data`—, o sigui que sap portar un píxel de qualsevol gris a
qualsevol altre. El rentat només fa falta als modes que compten des de paper blanc, que aquest sistema no demana.

**I la targeta, que fallava un arrencada sí i una no** (0.190.83). El símptoma era exactament aquest: unes vegades
`[SD] /sd mounted, 30436 MB` i unes altres `sdmmc_io_reset: unexpected return: 0x104` amb
`sdmmc_card_init failed`. La causa és al **seu propi exemple** (`sd_card`, en un comentari): *«LORA、SD use the
same spi, in order to avoid mutual influence; before powering on, all CS signals should be pulled high and in an
unselected state»*. Nosaltres no tocàvem mai el **CS del LoRa (GPIO46)**: flotant, el SX1262 contesta per MISO i
les ordres de la targeta tornen espatllades. Ara la placa declara els xips que comparteixen el bus
(`kSdQuietPins = {46, 1}`, CS alt i reset baix) i el muntatge els posa així abans de la primera transferència. **I
reintenta**: 10 MHz → 5 MHz → 400 kHz, tres intents, perquè una targeta que respon a la prova i llavors es rendeix
és una targeta massa apressada i no un disc trencat.

**Què costa una pintada, mesurat al vidre amb IDF** (0.190.94, l'amo: *«vull que les pintades a pantalla siguin les mínimes
necessàries i a la qualitat adequada per cada zona a pintar»*). El número que decideix tot el que ve després és aquest:

| Fet | Número | D'on surt |
|---|---|---|
| Una fila del vidre | **13 µs** | `line width: 13us, 260 cycles` de l'arrencada; 248 píxels a 20 MHz |
| Una passada sencera (540 files) | **7,0 ms** | 540 × 13 µs |
| `gc16` (neteja, setze grisos) | **38 passades → 442 ms** | els fotogrames de la TC2 a 18–21 °C |
| `gl16`/`gld16` (neteja suau) | **46 passades → 415 ms** | els mateixos |
| `du`/`a2` (dues tintes) | **2 passades → 110 ms** | els mateixos |

**I la conseqüència, que capgira una regla vella**: el panell es pinta **fotograma a fotograma i cada fotograma és sempre el vidre
sencer** —les files que no canvien s'envien en blanc, no s'estalvien—, o sigui que **una pintada costa els fotogrames de la tinta i no
la superfície**. Una tira de 33×273 amb `gld16` costa el mateix (427 ms) que el vidre sencer amb `gld16`; el que estalvia és **triar una
tinta de pocs fotogrames** i **no fer dues passades on en cap una**. D'aquí surten les decisions d'aquesta tongada: les caixes de la franja —el
rellotge i el títol— van amb `a2` i es netegen cada deu canvis (427 → ~160 ms de mitjana, amb el fantasma acotat a nou), i ajuntar dues
caixes que no es toquen **no costa res de temps** si són la mateixa tinta. El que sí que escala amb el rellotge és la fila: per això el pas de 10 a
20 MHz va baixar les pintades a la meitat (818 → 478 ms) i els fotogrames no s'hi poden tocar (docs/50, docs/95).

**I el rellotge del vidre, que anava a un quart** (0.190.84). El log de la placa ho deia i no ho vaig veure:
`Reducing the pixel clock from 20 MHz to 10 MHz` i tot seguit `from 10 MHz to 5 MHz`, en la mateixa arrencada. No és el
panell: `epd_lcd_init` de la llibreria crida **dues vegades** `check_cache_configuration()` —una des
d'`assign_lcd_parameters_from_config` i una altra ella mateixa— i aquesta funció **divideix el rellotge per dos** cada
cop, perquè l'Arduino d'aquest projecte munta la memòria cau de dades en línies de 32 bytes i epdiy les vol de 64. Amb la
crida duplicada, cada fila costava quatre vegades el que tocava: una finestra de 48 × 540 es pagava en **1661 ms**. La
duplicada s'ha tret (canvi local marcat dins de `lib/epdiy`), i `panel bus <mhz>` mou el rellotge en calent perquè sigui la
placa qui digui si aguanta els vint.

**I la velocitat de la CPU, tota per l'escala** (0.190.85). L'amo va apagar `Automatic scaling` i va veure igualment
`cpu 240 MHz from 80 (the glyphs of a page)`. Tres forats:

- **`hold_cpu` no preguntava res**: era l'única porta de la velocitat fora de la política, i per ella hi passaven
  l'arrencada (`kernel::boot`, a 240) i l'inici d'una app (`shell`, a 240). Amb l'escala apagada, la CPU pujava igual i
  el log deia la raó d'un camí que havia de callar. Ara una empenta no mou res si l'escala està apagada.
- **El commutador i el pas no es desaven**: `Automatic scaling` i `Speed:` vivien només a la RAM, o sigui que al primer
  reinici la placa tornava a l'escala automàtica i a 240. Ara es desen a la NVS (`cpuauto`, `cpuspeed`) i l'arrencada els
  respecta.
- **I amb l'escala apagada s'hi ha de baixar**: el rellotge d'un ESP32-S3 arrenca a 240, o sigui que no n'hi ha prou de
  deixar de pujar-lo; `power::boot` baixa al pas triat.

**I el FAT anava sense noms llargs** (0.190.96, el `errno 22` en tancar una app). La targeta es muntava —`/sd mounted, 30436 MB`— i al
desar les sessions deia:

```
[W][SD] cannot open /sd/session/home_eink/state for w: errno 22 (5 file(s) at once is the cap of this mount)
```

El número no era la capsa de cinc fitxers (aquest és només el context de la línia): **`EINVAL` és `FR_INVALID_NAME`** a la taula d'errors
de la FAT de la IDF, i `home_eink` té **nou** caràcters en un sistema de noms 8.3. La diferència era de configuració i no de codi: el
nucli d'Arduino porta `CONFIG_FATFS_LFN_STACK=y` i el nostre `sdkconfig` neix amb `CONFIG_FATFS_LFN_NONE=y`, o sigui que **la targeta es
muntava i cap fitxer amb nom llarg s'hi podia crear** —les sessions de les apps, i qualsevol ruta d'`/apps` o `/data` amb un nom de més
de vuit caràcters—. Ara hi és amb la pila, com el fabricant, i el sostre és el mateix de 255 caràcters (docs/50, docs/70).

**El verí del heap, encès una estona i apagat** (0.190.95). El primer flaix d'aquest entorn va fer un `StoreProhibited` a l'adreça `0xb`
dins del `tlsf` de la PSRAM (`remove_free_block`), o sigui que algú havia escrit fora del seu bloc i la llista de lliures havia quedat
trencada; el xoc va arribar amb `run home_eink &` i no s'ha tornat a veure mai més. Es va encendre `CONFIG_HEAP_POISONING_COMPREHENSIVE`
per caçar-lo —atura el codi **en l'escriptura** i diu el culpable— i no va cridar ni una vegada. **El seu preu és el que el fa de
diagnòstic i no de vida**: vuit bytes per bloc (`0xABBA1234` al davant i `0xBAAD5678` al darrere) i un `memset` del bloc sencer a cada
`malloc` (`0xCE`) i a cada `free` (`0xFE`), que en aquest sistema són blocs de 32 KB —les sessions de les apps— i de 246 KB —el canvas—.
Apagat; si el xoc torna, s'encén una estona i es reprodueix amb ell posat (docs/50, docs/75).

**I un build d'ESP-IDF per tenir el `sdkconfig`** (0.190.90, l'amo: *«podriem portar el projecte a esp_idf i així compilar com ens
surti dels collons les coses?»*). Sí, i és menys del que semblava: **vuit fitxers** tocaven el nucli d'Arduino i el que s'hi usava eren
tres coses —`Serial`, `ESP.restart()` i `delay()`—, perquè epdiy, els HAL, la wifi, Lua, el JSON, l'inflate i l'EPUB ja eren IDF o C
portable. L'entorn `lilygo-t5s3-idf` (docs/80) construeix la mateixa placa amb **IDF 5.1.2 de debò**, i el que calgué fou això:

| Peça | Què hi havia | Què hi ha |
|---|---|---|
| L'entrada | `setup()`/`loop()` del nucli | `app_main` a `src/main_idf.cpp`: el corrent de la placa, la PAL, el nucli i el torn per sempre |
| La consola | `Serial` (USB CDC del nucli) | les cinc respostes que el PAL demana sobre el **USB-Serial-JTAG** del xip, o la UART0 a les altres plaques; sense Bluetooth el log d'IDF calla i l'anell del sistema és l'únic que parla |
| La NVS | `Preferences` (embolcall d'Arduino) | `nvs_*` directe, que és el que l'embolcall fa per dins; i **el cercador té dues formes** —la 4.4 torna iterador, la 5.1 torna `esp_err_t` i el vol per paràmetre— |
| El disc | l'objecte `LittleFS` del nucli | `esp_vfs_littlefs_register` amb `format_if_mount_failed = 0` (la regla de no formatar mai no es toca) i POSIX per a la resta; un `LunokFile` de quatre crides fa la feina del `File` |
| La CPU | `setCpuFrequencyMhz` del nucli | `rtc_clk_cpu_freq_*`, que és exactament el que el nucli fa servir per dins |
| mDNS i BLE | sempre | `__has_include` i `CONFIG_BT_ENABLED`: sense ells la provisió va per **SoftAP** i ho diu |
| L'asm d'epdiy | `lut.S` | `lut_asm.S`: el builder d'espidf donava dos objectes al mateix nom |

**I des de la 0.190.176 aquestes dues portes no hi són** (l'amo: *«treu tot el codi arduino que puguis si te equivalencia
implementada en esp_idf»*): les vint-i-nou condicions `#if defined(ARDUINO)` de dotze fitxers, el `src/main.cpp` de `setup()`/`loop()`
i la clau `"arduino"` de les tres fitxes de `boards/` van marxar, i cada branca tenia la seva bessona d'IDF que és la que ja es
compilava. **I se'n va anar un parany**: la branca Arduino de `lunok_serial_begin` es cridava a si mateixa, una recursió infinita que
hauria petat el dia que es compilés. El que **no** s'ha tocat és el guard `ESP_PLATFORM` de `src/main_idf.cpp`: no és codi d'Arduino,
és el que evita compilar l'entrada de la IDF a l'emulador (docs/80, docs/85).

**El que això compra**, mesurat: RAM **100 128 B contra 132 320 B** (30,6 % contra 40,4 %), flaix **1 863 941 B contra 2 295 113 B**
(44,4 % contra 54,7 %), el disc idèntic (149 fitxers, 24 apps) i **`CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE 64`** al
`config/sdkconfig.h` del build, que és el número que epdiy mira abans de decidir el rellotge del vidre: amb el nucli d'Arduino val 32
i **no es pot canviar** —les seves lliberries venen compilades amb aquell número a dins—, i per això el vidre anava a 10 MHz. **El que
no està provat és el maquinari**: el primer flaix ha de dir `epdiy 2.0.0, 960x540 of glass at 20 MHz` sense cap `Reducing the pixel
clock`, i si el vidre surt amb una fila desplaçada un byte o la vora dreta d'una línia estirada, aquesta placa es queda a 10 MHz amb la
comprovació de la lliberry (docs/80, docs/95).

## Fitxa: M5 Paper v1.0 i v1.1

| | |
|---|---|
| Nom (`sys.board`) | `m5stack-paper` (les dues versions, un sol firmware: vegeu a sota) |
| Entorn | `paper`, amb la definició de placa del projecte a `boards/m5stack-paper.json` |
| Xip | ESP32-D0WDQ6-V3, 240 MHz, **8 MB de PSRAM** |
| Flash | **16 MB**, amb la taula de `partitions_16mb.csv`: 4 MB d'aplicació i 11,9 MB de disc. **El bus va a 80 MHz** (0.200.69): provat a la placa el 5/12, i l'arrencada ho diu ella mateixa (`SPI Speed : 80MHz`). És el que diuen ara les dues bandes que manen —`board_build.f_flash` del json de la placa i `CONFIG_ESPTOOLPY_FLASHFREQ`— després d'anys d'estar en desacord (docs/95) |
| Pantalla | **E-ink de 4,7 polzades, 960 × 540** (540 × 960 en vertical), **16 nivells de gris**, controlador **IT8951E** per SPI |
| Entrada | **Tres tecles** (una central `PWR` i les dues del costat) **i panell tàctil GT911** per I2C |
| Sensor | SHT30 (temperatura i humitat) i una EEPROM FM24C02 |
| Rellotge | **BM8563** amb pila de botó, a la I2C interna (0x51): es llegeix a l'arrencada i s'hi escriu l'hora a cada canvi d'època, o sigui que **sobreviu a treure el cable**. El seu `INT` **no arriba a cap GPIO** —al mapa del fabricant només el té la GT911, a GPIO36—: arriba al **circuit d'alimentació** (el SY7088), i per això la seva alarma és el que **torna a encendre la placa** quan s'ha apagat del tot (vegeu «Apagar-se de debò», a sota). **Quin dels dos rellotges ha agafat el despert ho diu `IClock::wake_keeper()`** (0.189.149): `"chip"`, `"timer"` o `"none"`, i és el que el registre escriu a la línia `armed on …` i el que `alarm.caps().keeper` contesta a una app, perquè «una alarma armada» sense dir on no explica per què una placa es desperta i una altra no |
| Bateria | 1150 mAh, amb divisor a **GPIO35** (×2): es llegeix (`esp32_battery`, ADC1 canal 7) i el % surt de la corba de `hal/battery.h`. La lectura són **quatre conversions d'ADC** (~100 µs cada una) i la caracterització del canal una vegada (~1 ms), o sigui **~400 µs per lectura**, que a l'emulador es paguen amb els temps engegats. **Pendent de creuar amb un multímetre**, que és l'única cosa que diu si el divisor i l'ADC diuen la veritat. De mà: `power.battery()` des de `lua`. A l'emulador la cel·la és **la d'aquesta màquina, prestada sola**: el **percentatge** passa per aquesta mateixa corba i no la tensió del portàtil, i `--battery-mv` hi posa un número si el vols triar (docs/85) |
| Expansió | Tres ports HY2.0-4P (A: G25/G32, B: G26/G33, C: G18/G19) i una ranura microSD |
| Consola | Pont USB-sèrie: **CP2104 o CH9102** segons la unitat (vegeu el bloc de sota) |

Pins que el HAL fa servir, i que són els de la llibreria del fabricant (`M5EPD.h`):

| Què | Pin |
|---|---|
| **Main power hold** (s'ha de mantenir alt o la placa s'apaga) | **GPIO2** |
| EPD: CS, SCK, MOSI, MISO, BUSY | 15, 14, 12, 13, 27 |
| Alimentació del panell / dels ports HY2.0 | GPIO23 / GPIO5 |
| microSD: CS (comparteix SCK/MOSI/MISO amb el panell) | GPIO4 |
| I2C intern: SDA, SCL | GPIO21, GPIO22 |
| GT911 (0x14) amb INT a GPIO36 · SHT30 (0x44) · BM8563 (0x51) · FM24C02 (0x50) | al mateix bus |

### El VCOM del panell: −2,30 V, i per què no es pot saber res més (0.200.69)

El controlador d'aquesta placa és un **IT8951E**, i el VCOM —la tensió comuna del vidre— s'hi escriu a l'encesa:
`WriteCommand(0x0039)` i dues paraules, `0x0001` i **2300**, que és −2,30 V. El HAL fa exactament això (`kArgsVcom` a
`it8951.cpp`), i ho fa perquè **és el que fa el fabricant**: `M5EPD_Driver::begin()` de la seva pròpia llibreria escriu
el mateix número, per a les dues revisions de la placa.

**I aquí s'acaba el que es pot saber.** El VCOM de debò és **per unitat** —un panell i un altre de la mateixa tirada
volen números una mica diferents, i per això als mòduls d'e-paper el valor va imprès a l'etiqueta del flex—, i en
aquesta placa **no hi ha manera de llegir-lo**:

- el controlador només té l'ordre d'**escriure'l** (`0x0039`, «tcon vcom set»): no hi ha cap «get» al mapa de registres
  de l'IT8951;
- la **FM24C02** del bus intern (0x50) no la toca mai la llibreria del fabricant —s'hi ha mirat, i no hi ha ni una
  lectura ni una escriptura d'aquella adreça enlloc—, o sigui que no és on el VCOM d'aquesta unitat viu;
- la forma d'ona i el VCOM que el controlador té a la seva pròpia flash són els de fàbrica.

O sigui: si una unitat fes **fantasma** o un contrast fluix, el primer sospitós és aquest número, i l'única manera de
saber el bo és **l'etiqueta del panell** (o el menú de fàbrica del fabricant). Fins llavors, −2,30 V és el valor del
fabricant i no una mesura d'aquesta placa.

### El tàctil: un GT911 que parla en registres de dos bytes (1/11)

El que se sap del xip, i d'on surt: del **mapa de registres** que fan servir les dues bases de codi del
fabricant —el `Touch_GT911` de `M5GFX` (el que M5 manté) i l'`esp_lcd_touch_gt911` d'Espressif—, que
coincideixen entre ells i amb el que la placa ja ha dit:

| Què | Valor |
|---|---|
| Adreça | **0x14** o **0x5D**, triada pel nivell de la línia `INT` durant el reset. Aquí `INT` és **GPIO36, que és una entrada**: el firmware no pot triar-la, i per això el driver **pregunta les dues** i es queda la que contesta. La pregunta és `II2c::present(address)` —una lectura d'un byte que no diu res— i no una lectura del producte id: preguntar a l'adreça on no hi ha ningú **no és una avaria** i no ha d'escriure cap línia d'error a l'arrencada (era `i2c: read of 14:8140 failed (ESP_FAIL)` fins a la 0.13.0) |
| Identitat | `0x8140`, tres caràcters: `9`, `1`, `1` (i un zero). Un xip que contesta una altra cosa és un altre aparell als mateixos fils |
| Registres | De **dos bytes** (`0x814E` és un estat, no un byte): el bus del HAL té una lectura de registre de 16 bits per a això (`II2c::read16`) |
| La configuració | `0x8047`, **186 bytes** i un checksum al final. La versió és el primer byte, els dos màxims (el marc) a `0x8048` i `0x804A`, i **quants dits** a `0x804C` |
| Un frame | L'estat a `0x814E` —bit 7 = «hi ha frame», bits 3:0 = quants dits— i fins a **cinc** punts de **vuit bytes** des de `0x814F`: `id` de traça, x, y, **mida** del contacte i un byte reservat |
| Per tancar el frame | **S'escriu un zero a `0x814E`**. Sense això el mateix dit es llegeix per sempre més, que és la manera més fàcil de fer una app que no respira |
| Dits alhora | El xip en pot reportar **cinc**, però **mana la seva configuració**: la unitat de la Paper diu **2** (`0x804C`, config 66, mesurat l'1/11), que és el «two-point touch» que anuncia el fabricant. El driver llegeix aquest número i el que no passarà mai és el que una app ha de rebre |
| «Pressió» | El camp de **mida** és l'àrea que el xip mesura sota el dit, no una pressió: dos dits que premen igual de fort donen dues mides diferents. S'exposa com a `size` i no s'inventa una escala |
| Velocitat | És un valor de la configuració del xip, i **es llegeix**: el byte de `0x8056` —quinze després de l'inici del bloc— són els hertzs que fa servir tothom (`5 + (byte & 0x0F)`, la fórmula que aplica el `M5GFX`), i el driver en fa els mil·lisegons d'un escombrat (0.188.1). La unitat de la Paper diu **vint hertz**, o sigui **un escombrat cada cinquanta mil·lisegons**, i la línia d'arrencada ho diu (`…, 2 fingers, 50 ms a scan`). **Importa perquè el nucli tanca un contacte després de tres escombrats de silenci**: amb deu mil·lisegons suposats la finestra era de trenta i un dit que caminava es donava per anat entre dos frames seus —el swipe es trencava en contactes d'un frame i la pàgina es passava «quan volia»— (0.188.1, docs/95) |
| Gestos | El xip en té de propis, i **ni el driver de M5 ni el d'Espressif els llegeixen**. Aquí tampoc: un toc, una premuda llarga, un arrossegament o dos dits són **formes del flux de punts**, volen dir el mateix a qualsevol vidre i es poden provar al PC amb un fals; un gest que inventa el xip només el pot fer servir una placa (docs/85) |
| Què costa llegir-lo | **Tres transaccions al bus del xip, que és de 100 kHz** i nou bits per byte (vuit i l'acknowledge), o sigui **90 µs el byte**: llegir l'estat, el marc dels punts i escriure el zero que el tanca. Sense dit són **400 µs** des de 0.174.4 (quatre bytes i una transacció: el zero no s'escriu quan el xip no té cap marc), amb un dit **1 830** (dinou bytes) i amb dos **2 550** (vint-i-set). El probe de l'arrencada és el producte id més els **186 bytes** de configuració: **~17 ms**, una vegada (mesurat al codi i a l'emulador, 1/11, docs/85) |

**Qui pregunta i quan (0.174.4)**: el vidre escombra el panell tot sol i **guarda el marc fins que algú el pren**, i el
nucli el pregunta **una vegada per escombrat** —deu mil·lisegons, `ITouch::scan_ms()`— i no a cada torn. Un torn d'un
mil·lisegon preguntant cada vegada és el 80 % del processador en una I2C de cent quilohertz que també és la del
rellotge, la FRAM i el SHT30, i la resposta no pot ser cap altra que la de la lectura anterior; l'emulador compta
aquestes lectures com a `missed` des del primer dia. Un vidre que no digui la seva velocitat (`scan_ms()` a zero) es
pregunta a cada torn, que és el que es feia abans. I el zero de tancament **s'escriu només quan el xip té un marc**
(bit 7 de l'estat), com fan els dos drivers del fabricant: dir-li que no té res quan no té res eren tres bytes al bus a
cada lectura (docs/95).

**I des de la 0.188.0, el vidre avisa en lloc de ser preguntat.** El GT911 té una sortida `INT` que **baixa quan un
escombrat té un marc**, i al Paper eixa línia és **GPIO36**: la mateixa que el xip mira en sortir del reset per triar
adreça (0x14 o 0x5D) i que, com que és **d'entrada**, no es pot conduir però **sí escoltar**. És el que fa el codi del
fabricant —`M5EPD.cpp` crida `TP.begin(21, 22, 36)` i `GT911::begin` hi penja `attachInterrupt(pin_int, ...,
FALLING)`— i el que fa ara aquest HAL:

- `esp32_gt911(bus, int_pin)` configura el pin com a **`GPIO_INTR_NEGEDGE`** sense pull (el xip el mena) i hi penja un
  handler **a IRAM** que només aixeca un `volatile bool`. Una interrupció no pot esperar el flash, i **el bus no és cosa
  d'una interrupció**: el marc es llegeix fora, al torn.
- `read()` respon **zero sense tocar el bus** quan la línia encara no ha avisat, i baixa el flamenc quan ha llegit el
  marc, quan l'estat diu que no n'hi ha i quan el xip no contesta.
- `ITouch::warns()` diu si aquest vidre avisa, i el nucli se'n refia: **un vidre que avisa es pregunta a cada torn**
  (no costa res) i un que no avisa es pregunta al ritme de `scan_ms()`. La porta dels deu mil·lisegons de la 0.174.4 es
  queda per als que no avisen.

**El que es guanya i què no**: amb ningú a la pantalla, les lectures de **400 µs** cada deu mil·lisegons —un **4 %** d'un
bus de 100 kHz que es comparteix amb el rellotge, la FRAM i el SHT30— **desapareixen**, i el marc es pren **el torn que
arriba el flamenc** en lloc de fins a deu mil·lisegons després. Amb un dit, la lectura és la mateixa (**1 830 µs** per
marc) perquè el marc s'ha de llegir igual. **La precisió no canvia**: els punts són els del xip i la línia només diu
«hi ha alguna cosa» (docs/95).

**I des de la 0.189.0 el nucli decideix abans que la pàgina senti res.** Cada marc del vidre anava a
`luabind::ui_touch_progress` i la pàgina decidia a cada un què volia dir; els controls, doncs, veien **els fotogrames
d'un gest** i el que un lliscament fos una premuda depenia de quants marcs arribessin —que és el que va obrir una fila
amb un swipe quan una pintada s'empassava els torns (docs/95, 0.188.9)—. Ara `kernel::touch::poll()` **no envia cap
fotograma** mentre el dit és a sobre: al final del contacte diu una sola cosa a la pàgina —la premuda i el relleu del
punt on va caure (`ui_touch_progress`), o **un gest** (`ui_gesture`) amb el punt i el viatge del contacte sencer— i la
decisió queda escrita a `kernel::touch::last_contact()`, que és el que la prova de `test_touch` mesura. El gest no és
un toc: un contacte que ha caminat no activa mai una fila, un botó ni una targeta (docs/30).

**I el contacte és de la pàgina on va començar, no de la que hi hagi quan s'acaba** (0.189.100, l'amo: *«en tornar al
Home se m'han obert apps totes soles … és simplement que un event de la vista anterior arriba a la vista nova (actual)?»*).
La premuda d'un control es lliura en aixecar el dit i **amb el punt on va caure**, o sigui que un dit que era al vidre
quan l'app va canviar clicava el control de la pàgina nova que hi hagués sota aquell píxel —a un llançador, una cel·la, i
una cel·la obre una app—; i la cua de gestos i la finestra dels tocs sobrevivien al canvi, així que el toc de la pàgina
anterior (que es diu 350 ms després de llevar el dit) arribava a una app que no hi era quan va passar. `shell` ho diu a
`kernel::touch::forget_the_page_before()` quan una app se'n va i quan n'arriba una altra: la cua i els tocs es buiden, el
parell de dits s'oblida i **el contacte que hi ha al vidre es marca com a de ningú (`kNobodys`)** —`poll()` no en diu res
a la pàgina ni a la cua fins que el vidre diu que el dit ja no hi és— (docs/30). I la pàgina nova **no hereta el que el xip
encara té a dins**: el GT911 escombra sol i guarda el marc de l'últim escombrat que va trobar algú fins que una lectura
se l'emporta, i el nucli no gira mentre una app es llegeix i es compila, o sigui que un toc sobre un vidre buit es lliura
després del canvi (`g_page_wants_an_empty_glass`) i clicava la cel·la del llançador de sota el dit. La pàgina nova ha de
veure el vidre buit abans que cap contacte sigui seu.

**I el que una app no pot fer: menjar-se els torns** (0.189.65, l'amo: *«no es possible, ja que bloqueja les lectures del
tàctil i no "pilla" els gestos per falta de mostres»*). El tàctil es pregunta **un cop per torn** —`touch::poll` és al
`kernel::turn`—, o sigui que **el ritme del torn és el sostre de la resolució d'un gest**: una app que pinta un frame de
64 × 64 amb `du` gasta **194 ms** per volta i el tàctil es llegeix a **cinc hertzs**, i un lliscament de tres-cents
mil·lisegons arriba amb una o dues mostres, que és un contacte que no ha caminat. La prova és l'app `loading`, que no és una
app per a una persona i ho diu: **una animació al vidre d'aquest sistema es menja els gestos**, i no és un defecte de
l'animació sinó del mostreig. Una app que vulgui les dues coses ha de pintar **menys sovint que el tàctil llegeix** o deixar
els torns lliures entre frames.

**El que hi ha escrit, l'1/11**: `ITouch` al HAL, el driver sencer (les dues adreces, la configuració,
el marc dels cinc punts, el zero de tancament), **les tres crides de Lua** (`touch.caps`, `touch.read`,
`touch.gesture`), els gestos fets pel nucli (`tap`, `double`, `triple`, `long`, `drag` amb un dit o
amb dos, `two` i `pinch`, amb la mateixa finestra que el botó), una app que llegeixi el panell en bucle i la
línia de l'arrencada —`touch: GT911 at 0x14, config N, 540x960, 5
fingers`— que diu què és aquesta unitat sense un oscil·loscopi. **La capacitat s'anuncia** quan el xip
contesta, perquè ara una app ho pot fer servir. La **rotació compartida amb el panell** ja hi és
(0.18.1): una sola rotació per al dibuix i per al toc, amb els `x`/`y` i els `dx`/`dy` dels gestos
convertits en un sol lloc. **El que falta**: una mesura al xip —**a quina velocitat mostreja** (docs/95,
E-6)— i, del pas 8, la política d'energia de la I2C i de les alimentacions.

### El GT911 i l'energia: què té el xip, i què s'hi fa (0.190.105)

L'amo va demanar *«Estalvía el maxim d'energia possible al panell... Manté el panell en un consum baix fins a detectar un dit, llavors
pujes la poténcia del panell durant uns segons i la tornes a deixar en LOW_LEVEL_QUERY»*, i la resposta surt del driver del fabricant
(`TouchDrvGT911.hpp` de `SensorLib`), que és l'única cosa que el xip té de debò:

| El que el xip té | On | Què fa |
|---|---|---|
| **Quatre modes de la línia** | `0x804D`, bits 1:0 | `0x0` vora de pujada, `0x1` vora de baixada, **`0x2` nivell baix**, `0x3` nivell alt. El de nivell baix (*«Keep high level when idle, and switch to low level when touched»*) és el que el seu exemple en diu el de menys consum: la línia es queda baixa mentre hi ha un dit i el host no ha de preguntar res |
| **El ritme d'escombrat** | `0x8056` | `5 + (byte & 0x0F)` hertzs, o sigui **de cinc a vint**: és l'única palanca que canvia el que el xip gasta escombrant |
| **Dormir i despertar** | `0x8040 = 0x05` | el comandament de son del xip; el despertar és un pols de vuit mil·lisegons a la línia (`sleep()`/`wakeup()` del fabricant) |
| **Quants dits** | `0x804C` | aquesta unitat en declara dos (mesurat a la Paper, 1/11) |
| **El botó de casa** | llista de punts | el fabricant té una crida per al «botó de casa» del panell; aquí no es fa servir perquè **un gest és una forma del flux de punts i no una cosa que el xip inventa** (docs/50, docs/85) |
| **Gestos propis** | — | el xip en té i **ni el driver de M5 ni el d'Espressif els llegeixen**; aquest tampoc (el mateix motiu) |

**I el que aquest projecte hi fa, que és el que ell demanava**: el xip neix i es queda en **`LOW_LEVEL_QUERY` i deu escombrats per
segon** (`kGt911QuietHz`); quan un marc porta un dit, el ritme puja **al que la unitat porta de fàbrica** (vint en aquesta) i s'hi queda
**cinc segons** després de l'últim dit (`kGt911HoldFastMs`), i quan el vidre calla torna al terra. El canvi de règim costa una lectura de
186 bytes i tres escriptures —la configuració, el `checksum` a `0x80FF` i el «fresh» a `0x8100`, que és la seqüència del
`reloadConfig` del fabricant— i per això es fa quan canvia el règim i no a cada marc. **El deu i no el cinc** perquè el primer toc d'un
vidre adormit espera un escombrat: a cinc hertzs són dos-cents mil·lisegons abans que el xip noti el dit, i cent és el que una pàgina que
triga mig segon a pintar pot amagar (docs/50, docs/95).

**I el règim es pot desactivar des de la pestanya Input** (0.190.107, l'amo: *«afegeix a Settings->Input un toggle que posi "Adaptative touch
scan", aquesta opciò activa o desactiva el comportament del panell de baixar la sensibilitat i pujar-la quan hi ha dit. Deixant el panell a
máxima velocitat mentre estigui el dispositiu despert. En cas de lightsleep o deepsleep cada mode el configurarà com necessiti (low/off)»*).
El commutador *Adaptative touch scan* (`cfg.touch_adaptive`, `touchscan` a la NVS) encès és el que hi ha des de la 0.190.105; apagat, el
controlador **es queda al ritme de la unitat** mentre la placa és desperta i només baixa quan ha de dormir. **I qui mana en el son és el son**,
no el commutador: un son profund que escolta un dit posa el vidre al terra (`quiet_now`) abans d'armar la línia —perquè el que ha de passar és
que caigui, no que caigui amb precisió—, i un que no l'escolta **l'adorm del tot**; en tornar, el règim de la persona es torna a posar
(docs/30, docs/50, docs/60).

**I el terra del son no era un règim de guàrdia** (0.192.28, l'amo: *«Els panells desplegables del sistema deixen de funcionar al tornar
d'sleep? … Estic segur que baixes la velocitat i no la tornes a pujar al despertar. Perqué si pitjo botons si que va … si que em deixa fer
swipe de costat i canviar la página del grid»*). El que deia el paràgraf de dalt era cert per a mitja veritat: `quiet_now` baixava el xip a
deu escombrats per segon abans de **qualsevol** dormida, i **cap camí el tornava a pujar**. Amb la llum del vidre encesa no es notava, perquè
`set_brisk` (i `settle`, que és qui escriu el byte) tornen el ritme de la llum; amb la llum apagada —que és com es prem *Sleep* de nit— el
`settle` adaptatiu només sabia **baixar** (la seva branca només actua quan el ritme ja és el de la unitat) i la placa es quedava escombrant a
deu hertzs fins que un dit la pujava. I a deu hertzs un escombrat cada cent mil·lisegons, el primer gest després del son —una **fregada curta
a la barra**, que és com s'obre un panell de dalt o de baix— cau entre dos escombrats i arriba com un toc, mentre que una fregada llarga de
costat, la de passar la pàgina de la graella, sí que hi cap: exactament el que l'amo va veure, i el que un `Reboot` arreglava perquè una
arrencada torna a llegir el ritme del xip. El T5S3 **només baixa al terra quan la placa baixa de debò** (`g_going_deep`), perquè una
becaina torna de seguida i el panell s'hi ha de sentir com abans, i les dues línies surten al registre (`the panel goes to 10 Hz for the
sleep`, `the panel is back from the sleep at 20 Hz`) (docs/30, docs/50, docs/60, docs/95). *(La meitat d'aquell arranjament no podia
funcionar i s'explica al paràgraf següent.)*

**I la meitat que ho havia de recordar vivia a la RAM d'un objecte que el son s'emporta** (0.200.19, l'amo: *«quan està en sleep i s'activa
el "Wake on touch" al tornar sembla no anar bé... torna a 20hz?»*). La 0.192.28 va deixar una marca (`Gt911::napping_`) que `quiet_now`
posava abans de baixar i que el primer `settle` llegia en tornar. **Un son profund és una arrencada**: la placa reinicia, el driver neix nou i
la marca sempre és falsa, o sigui que la branca no s'executava mai; i amb la llum del vidre apagada —que és com es prem *Sleep* de nit— el
`settle` adaptatiu tampoc no pujava res, perquè la seva branca només baixa quan el ritme ja és el de la unitat. El resultat era el que l'amo
veia: **amb «Wake on touch» encesa, la placa tornava a deu escombrats per segon i s'hi quedava**.

Ara el que decideix el ritme és `probe`, i ho pregunta al xip: **`esp_sleep_get_wakeup_cause()`** diu si aquesta arrencada ve d'un son, i
aleshores el panell comença al **sostre de la seva taula (vint hertzs)** amb els cinc segons del *burst*, perquè el primer gest després de
dormir és justament el que una persona espera que passi de pressa. `settle` és **una sola política** i té tres coses: la llum del vidre, el
*burst* d'un dit o d'un despertar, i el terra d'un vidre que ningú no mira. I el ritme té **una sola veu**: la lectura d'un dit ja no escriu el
byte pel seu compte —només mou el rellotge del *burst* i demana `settle`—, perquè dos escriptors del mateix byte feien pujar i baixar el xip a
cada marc del mateix contacte i cada escriptura és una lectura de 186 bytes i tres més (docs/50, docs/95).

**I el son lleuger escolta el dit, que abans no** (0.200.19): `Esp32Power::sleep` armava `arm_the_doors` per a **tots dos** sons, i les portes
del profund (`ext0`/`ext1`) no armen res en un son lleuger; el que escolta un GPIO en una becaina és `gpio_wakeup_enable`, que és el que fa
`open_the_nap_doors` —i `nap()` sí que el feia servir i aquest camí no—. O sigui que un `sleep light` amb «Wake on touch» es quedava amb el
temporitzador i el cable, i el dit no el tornava. Ara el son lleuger obre les portes de la becaina (i les torna a tancar en sortir, que és el
que restitueix la vora de baixada del pin del vidre), i si no es poden obrir cau al camí de sempre (docs/50, docs/60).


**I el pitjor era més avall: la fila que decideix qui rep el dit era la de la vista** (0.192.32, l'amo: *«ES EL CODI QUE NO REACCIONA…
consulta com estàn després de tornar d'sleep. mil duros que no hi son»*). La fregada curta que obre un panell no arribava perquè el tàctil li
preguntava a **la vista de l'app** (`ui::canvas().y`) quines files eren de la barra, i amb el vidre sencer d'una app —offset zero— cada dit de
les primeres quaranta-vuit files era de la pàgina: el registre de l'amo deia `the contact at 286,6 is the page's` una vegada i una altra i cap
gest portava `on the bar`, que és el que `panel::poll` mira. Ara la fila que decideix és **la del vidre** (`bar::visible()` i `bar::height()`,
i `display::height() - bar::strip_rows()` per a la franja), la línia del contacte diu amb què ha comptat (`bar 1 of 48 rows, view at 48`) i un
vidre sencer té el gest de tornada: baixar des de les primeres files torna la barra i obre la targeta de dalt, i pujar des de les últimes obre
la de baix (docs/30, docs/46 D1, docs/50).

**I el registre deia `outside the glass of 0x0`** (0.192.33, l'amo: *«PERQUE LES PUTES BARRES DE SISTEMA NO? i perqué només deprés de
l'Sleep? QUE FAS DIFERENT AL BOOT JODER?»*, i tot seguit *«el log es diferent d'abans de dormir»* — i tenia tota la raó—). A deep sleep deixa el
controlador del vidre **adormit** i subjecta el seu reset, i la tornada fa el pols del reset abans de res (`hold_the_power`); el GT911, quan
se li demana la configuració just després, encara no l'ha carregada a `0x8047` i **la lectura torna cent vuitanta-sis zeros**: el driver es
quedava amb un vidre de **`0×0`** i la línia del perfil —la que en una arrencada en fred diu `config 66, 540x960`— deia `0x0`. Amb un marc de
zero, `orientation::turn` **refusa cada dit**, o sigui que la bandera de la barra i la de la franja no es posen mai i **cada contacte de les
primeres quaranta-vuit files era de la pàgina**: les dues targetes mortes, les pàgines funcionant, i res al registre que ho digués. Tres
reparacions, de la fonda a la externa: el driver **demana la configuració fins a cinc vegades** (vint mil·lisegons entre una i l'altra) i una
mida de zero no compta; si no arriba, es queda amb el que la unitat té de fàbrica i ho diu al perfil; **el nucli no depèn del número del
xip** (un marc de zero és el de la pàgina girat enrere, `turn_frame`); i **les dues targetes pregunten per la fila del vidre on va caure el
dit** (`Gesture::glass_y`, presa abans de treure-hi l'offset de la vista) en comptes de la bandera que el gir del marc va concloure, o sigui
que ni una vista ni un xip poden deixar les barres del sistema sense dits (docs/30, docs/50, docs/95).

**I el panell va al ritme de la llum** (0.190.119, l'amo: *«El touch va per interrupció oi? perqué triga tant en respondre? sembla polling»*). La
línia del GT911 **sí que és una interrupció** i l'ISR només aixeca un flag (el bus no es toca des d'una interrupció), però el que feia l'efecte de
*polling* era el xip: aquesta unitat escombra el vidre a **deu hertzs** —la seva pròpia configuració ho deia a l'arrencada, `10 Hz quiet, 10 Hz
awake`— i el terra que el driver hi posava era el mateix número, o sigui que el *burst* de cinc segons després d'un dit **no tenia res a apujar**:
un marc cada cent mil·lisegons i un toc que necessita **dos** (la baixada i l'aixecament) són dos-cents mil·lisegons abans que una pàgina en sàpiga
res. Ara `Gt911::set_brisk` posa el xip a **vint hertzs** mentre la llum del vidre és encesa (`led::glass_is_lit`: retroil·luminació, commutador
encès, nivell diferent de zero i el dim no l'ha apagada) i el torna al terra quan la llum s'apaga; el tàctil el pregunta a cada torn i el driver
només escriu al xip quan el règim canvia. **I la vora desvetlla el nucli**: l'ISR hi empenta un `pal::kEventTouch` amb
`IQueue::push_from_isr` (`xQueueSendFromISR` a l'ESP32), de manera que el torn no espera els seus deu mil·lisegons —ni els quaranta d'una
becaina— per mirar el vidre; el marc es continua llegint del torn i no de la interrupció (docs/30, docs/50, docs/95).

**I la interrupció deia ser a la IRAM i no ho era** (0.190.206, l'amo, després del segon `Interrupt wdt timeout`: *«No toquis la interrupció!
troba perqué falla»*). `on_the_line` era `IRAM_ATTR` amb aquest comentari al costat —*«una interrupció pot arribar mentre es llegeix la flash»*— i
**tres de les seves quatre crides eren a la flash**: l'accessor `pal::system()` (0x4010526c), `queue()` (0x4022cd80) i el `push_from_isr` virtual
amb el seu thunk (0x40104a0c i 0x40104a70). Amb la memòria cau de flash apagada —una pàgina de la sessió, una font, una pintada— una crida a la
flash **no espera**: executa el que hi hagi, i el xip se'n va a un bucle dins d'una interrupció que el watchdog d'interrupcions mata. La finestra és
petita (entre `vTaskSuspendAll` i `esp_intr_noniram_disable`, `spi_flash/cache_utils.c`) però un dit que hi caigui la troba, i és per això que el
crac era reproduïble tocant el vidre i no pas constant.

**El que s'ha fet no és treure l'empenta, és fer-la certa**: `pal::wake_the_kernel_from_isr()` és una funció lliure —cap taula de mètodes virtuals
pel camí— que crida un mètode **no virtual** de `EspSystem` (`wake_an_isr_here`, també `IRAM_ATTR`) i que empenta `kEventTouch` a la cua; al darrere
només hi queden `xQueueSendFromISR`, `xTaskGetSchedulerState` i `_frxt_setup_switch`, que aquesta IDF ja té a la IRAM, i `memset`, que és a la ROM.
`push_from_isr` continua existint per a la plataforma de l'emulador i per a qui no és una interrupció, però l'ISR ja no la crida. I la línia aixeca el
flag i empenta **un cop per fotograma**: el xip la baixa un cop per escombrat i el fotograma el llegeix el torn, o sigui que una segona vora abans que
el torn llegeixi la primera no té res a dir. La interrupció és de nivell 1 compartida (`gpio_install_isr_service(0)` → `ESP_INTR_FLAG_SHARED` →
`LEVEL1`), que és la condició perquè `portYIELD_FROM_ISR` sigui legal; i el relleu es demana només si el planificador el pot prendre, perquè la
finestra de l'escriptura el té suspès. **Comprovat al binari de la Paper** amb `nm`/`objdump`: `on_the_line` 0x40088ed0 → `wake_the_kernel_from_isr`
0x400817d8 → `wake_an_isr_here` 0x40081760 → `xQueueGenericSendFromISR` 0x40097244 / `xTaskGetSchedulerState` 0x40098938 / `_frxt_setup_switch`
0x400997fc, tots dins de la IRAM (0x40080404–0x4009e77c), i `memset` 0x4000c44c a la ROM (docs/50, docs/95).

**I el que costa una pintada es pregunta a la placa, amb `panel bench`** (0.190.123, l'amo: *«Mes cosetes per la pantalla eink! Vull que facis possible això
dels 60hz»*). La forma d'ona d'aquest panell —la TC2 que el build porta compilada— té **vint-i-dues fases pel `du`** i **trenta-vuit pel `gc16`** a la
temperatura ambient, i una fase costa uns dotze mil·lisegons i mig a pantalla sencera: o sigui que el mode més ràpid que aquest vidre té és ~275 ms i
no hi ha cap paràmetre que el baixi, perquè el que es mou és la tinta. Els 60 fps de l'exemple del fabricant (`epd_60fps_probe`) **no són aquest camí**:
és un driver de vídeo propi, I80 + DMA, que **salta la LUT** i envia dos bits per píxel amb comptadors de polsos per píxel (el seu propi README diu
que és per a experiments de refresc i ghosting). Per deixar de discutir-ho de memòria, `panel bench` pinta tres àrees (el vidre sencer —960×540, i no
la pàgina de 540×960, que va ser el primer error— una franja de quaranta-vuit files i una cel·la de 120×80) amb les tres qualitats, descarta la primera
pintada de cada combinació i dona la mitjana de tres amb el sostre d'imatges per segon. **La pintada de mesura ha de tenir un canvi de debò**:
`ISurface::paint_for_the_count` fa el mateix camí que una pintada —tensions amunt, forma d'ona, tensions avall— però **gira l'àrea del framebuffer**
abans i la torna a girar a la crida següent, perquè la primera versió mesurava una àrea que ja estava pintada i epdiy contestava **1 ms** (el `diff`, no
cap pintada: l'amo ho va veure amb mil imatges per segon en una franja). El nombre de crides per combinació és **parell**, o sigui que la imatge acaba on
era (docs/50, docs/95).

**I el número que va canviar el que fa la UI és que l'àrea no compta** (0.190.141): la mateixa sessió de bench, amb el bus a vint-i-quatre i les
tensions calentes, dona **448 ms** per a la pàgina, **456** per a la franja de quaranta-vuit files i **456** per a la cel·la de 120 × 80 amb `gl16`
—i 383, 383 i 393 amb `gc16`—. És a dir que pintar una cel·la costa el mateix que pintar el vidre sencer, perquè epdiy envia les 540 files sempre i les
que no han canviat hi van en blanc. O sigui que **el que una UI estalvia en aquest vidre és el nombre de pintades i no la mida de les caixes**, i és el
que fa l'ajuntament del damage del torn: vegeu *el control de danys* (docs/50, docs/95).

**I les vuit taules d'epdiy són triables pel nom** (0.190.135, l'amo: *«podries afegir tots els waveforms? els vull provar»*). `builtin_waveforms.c`
de la llibreria inclou **cada taula que porta** —les dues del nostre panell (`ed047tc1` i `ed047tc2`) i les sis dels seus altres vidres (`ed060sc4`,
`ed060sct`, `ed060xc3`, `ed097oc4`, `ed097tc2`, `ed133ut2`)—, o sigui que totes són al binari i el que faltava era el nom per triar-ne una. `panel wave`
les llista amb un asterisc a la que hi ha, i `panel wave <nom>` canvia el punter de l'estat. **Les sis que no són d'aquest panell no hi són per
qualitat**: són de vidres de sis, nou i tretze polzades i el que faran és pintar amb la forma d'ona d'una altra tinta —es proven per entendre els
grisos, no per quedar-s'hi—, i una taula que no tingui el mode que es demana ho diu a la línia de la pintada (`with an error`), no es penja (docs/50, docs/95).

**I la forma d'ona es pot canviar en calent, i aquesta placa en té dues** (0.190.134, l'amo: *«pots canviar `epdiy_ED047TC2.h` i si provem la
C1? Els colors a la C2 no semblen correctes del tot... els 2,4 i 8 colors es veuen bé, pero els 16 no tant»*). El build porta compilades les
dues taules del panell, i el que decideix quina es fa servir és **un punter de l'estat d'epdiy** (`state->waveform`), o sigui que
`panel wave tc1|tc2` les canvia **sense reiniciar** i la pintada següent consulta la nova. I no són la mateixa taula: la **C2** té **set
rangs de temperatura** (3 °C cadascun, de 0 a 48) i **tres modes** —`du`, `gc16` i `gl16`—, mentre que la **C1** té **un sol rang (20-30 °C)** i
**cinc modes**: els tres d'abans més `MODE_EPDIY_WHITE_TO_GL16` (0x10) i `MODE_EPDIY_BLACK_TO_GL16` (0x11), que són els comptes que arrenquen
d'un paper blanc o d'un paper negre i que l'altra taula no porta. **El mode de setze grisos de la C1 és el que el nostre driver vell anomenava
així** («quinze empentes en què cada nivell rep cap al negre mentre li calgui, i només per a un píxel que ve de blanc»); si els grisos de la C2
no surten, el candidat és aquest, i demana una neteja a blanc abans de la matriu (docs/50, docs/95).
**I la C1 s'ha provat i s'ha deixat**: la 0.190.284 va arrencar amb la taula dels exemples del fabricant (`ED047TC1` amb
`EPD_BUILTIN_WAVEFORM`) i la 0.190.286 torna a la C2 (l'amo: *«deixa la C2 al final»*). Les dues són al binari i el que decideix
quina es pinta és un punter de l'estat d'epdiy: `panel wave tc1|tc2` les canvia en calent, i el log de l'arrencada diu quina hi ha
(«the waveform is the …»). Els mil·lisegons de `panel bench` de més amunt són els de la C2, que és la que es queda.

**I la temperatura amb què es tria el rang era una constant** (1.0.12, l'amo: *«el rang de temperatura es manual?»*). La taula de la
C2 té **set rangs de tres graus de 0 a 48 °C**, i epdiy en tria **un a cada pintada** (`epd_hl_update_area(..., temperature, area)`); el
que passava és que la placa que li donàvem —`epd_board_v7`— contesta sempre **vint graus** (`epd_board_ambient_temperature()` és
`return 20;`, al nostre `lib/epdiy` i al de LilyGO), o sigui que el rang no canviava mai i una placa a l'hivern o al sol es pintava amb
el de l'oficina. Ara el panell pregunta **el termòmetre que aquesta placa sí que té**: el `Temperature()` del BQ27220 (0x06, dècimes de
kelvin) de la cel·la, que és el número que el fabricant mateix imprimeix (`getTemperature() / 10.0` al seu exemple). Es llegeix **com a
molt cada deu segons** —una pintada de cinc mil·lisegons no ha de pagar una transacció d'I2C per dir el mateix— i es diu al registre
quan se sap (`the waveform is chosen for …`). **És un proxy i no el vidre**: el termòmetre del panell no hi és, la cel·la és a la
mateixa placa i no es mou amb el que fa el processador (el sensor intern del xip sí), i `panel temp <c>` en té un de posat a mà per
comparar dos rangs a la mateixa imatge; `panel temp auto` el torna a deixar a la cel·la. Si el gauge no contesta, es queda el vint de
sempre i el prompt ho diu (docs/50, docs/95).

**I el frame no es pot tallar amb el pipeline d'epdiy** (0.190.126, l'amo va provar `panel bands on` i la placa va quedar penjada per *task watchdog*). La
idea era bona i el driver d'aquesta casa la feia abans de l'epdiy —acabar el frame a l'última fila bruta, que és el que fa que una franja de quaranta-vuit
files costi quaranta-vuit files i no cinc-centes quaranta—, però el render de l'epdiy no és un bucle de files: són **dues tasques de preparació** que
reparteixen les línies en dues cues de trenta-dues, un ISR que les consumeix i un DMA que les demana, i el frame s'inicia quan la línia **seixanta-tres**
ja està preparada perquè el DMA tingui reserva. Amb un frame de noranta-sis files, el marge que queda després del disparador és de trenta-tres, el ISR
es queda sense cua (`EPD_DRAW_EMPTY_LINE_QUEUE`, 0x400 → `line buffer underrun occurred!`) i el `epd_prep` no torna mai: el watchdog de tasca mata la
placa. **El commutador s'ha tret del nucli** en lloc de deixar-lo penjat allà; si s'hi torna, és amb el disparador escalat i amb la placa a mà (docs/50,
docs/95).

**I el negre del dim passa pel comptable del que s'ha pintat** (0.190.122, l'amo: *«No veig que el backlight es recuperi al tornar a tocar la pantalla...
triga molta estona en encendre per algún motiu? surt al log informació sobre l'apagada i l'encesa del backlight?»*). L'apagada pintava el negre **pel
darrere** —`fill` i `show` a pèl— i deixava `g_shown` dient el nivell d'abans, o sigui que en tornar el dit `paint` veia el mateix color que creia que hi
havia, no veia res a fer i **no encenia res**; la llum tornava quan una altra cosa del sistema posava el flamenc de brut, i això és el «triga molta
estona». Ara el negre és un `paint(0, 0, 0)`, que apunta el que ha pintat, i les tres transicions es diuen al registre com a **marques** (no les filtra
el nivell): `[I][LED] the glass's light is out: 60 s with nobody on the board`, `… is back at 42: a finger on the glass` i `… is back at 42: the board
is in use again` (aquesta última quan qui la desfà és una tecla o un byte de consola, que també mouen la quietud) (docs/30, docs/50, docs/75).

**I el dit que ha demanat el son no és un dit que desperti la placa** (0.190.121, l'amo: *«Al activar l' sleep amb el táctil connectat (settings->battery),
el dispositiu es desperta de seguida. Quelcom similar passava amb l'm5paper recordes?»* — i sí: era el mateix, i a la Paper ja estava resolt des de la
0.190.16). El son profund d'aquesta placa s'arma amb `ext1` i **`ANY_LOW`**: la pregunta no és «hi ha un dit» sinó «**alguna d'aquestes línies és baixa
ara mateix**», i el dit que acaba de prémer el commutador —o el marc que el controlador encara no ha lliurat, o la línia que el `LOW_LEVEL_QUERY` deixa
baixa mentre el contacte dura— fan que el xip torni abans d'haver-se adormit, una vegada i una altra. El que lleva la línia és **llegir el marc i
tornar-li l'estat** (`flush`, el `0x814E` a zero de M5Unified #91) i el que diu si ja és alta és el pin, o sigui que l'armat és un **bucle**: alliberar,
mirar, i si el dit encara hi és esperar deu mil·lisegons més, amb el mateix topall d'un segon que la Paper (`kTouchReleaseMostMs`). Si no puja, el
tàctil **no és una porta d'aquest son** i el log ho diu: val més tornar pel rellotge i per la tecla que no dormir gens. I com que `ANY_LOW` val per
a les tres línies, les altres dues també es miren abans d'armar: un rellotge que encara no ha deixat anar la seva interrupció i un BOOT que ja és
premut són portes obertes i es diuen amb el seu pin (docs/50, docs/60, docs/95).

**I el commutador `Wake on touch` de la pestanya Battery té feina en aquesta placa** (0.190.105). Encès vol dir que el controlador es
queda despert, en el seu règim de menys consum, durant tot el son profund, i que la seva línia (GPIO3) és una porta: **un dit al vidre
torna la placa**. Apagat vol dir que **el controlador s'adorm amb el xip** (`writeCommand(0x05)`) i que la placa només torna pel rellotge;
sense alarma a la cua, doncs, no hi ha camí de tornada i el sistema ni tan sols ofereix la baixada (`can_deep_sleep()`). I la línia es
neteja abans d'armar-la: un controlador amb un marc sense prendre la té baixa, i un son armat en «aquesta línia baixa» tornaria de
seguida, una vegada i una altra (docs/30, docs/60).

### Els números de la placa: el RNG del xip, i per què cal la ràdio o l'ADC (0.174.8)

**El que diu Espressif, i és cert a mitges.** El capçal de `esp_random()` de l'IDF que enllaixa aquest build
(`esp_hw_support/include/esp_random.h`) diu, literalment: *«If Wi-Fi or Bluetooth are enabled, this function returns
true random numbers»*, i en qualsevol altre cas et mana al capítol «Random Number Generation» de la guia. El motiu
és al xip i no a la documentació: en aquesta família —l'ESP32 de tota la vida, el del Paper i els ATOM— **el número
aleatori no té cap registre propi**: es llegeix del registre del **perifèric de Wi-Fi**, `WDEV_RND_REG`
(`soc/esp32/include/soc/wdev_reg.h`, `0x60035144`, «hardware random number generator»), i el que el remena és el
**soroll de radiofreqüència** de l'etapa de ràdio. Amb la ràdio apagada el registre no es refresca i `esp_random()`
pot tornar **el mateix número una vegada i una altra** —que és exactament el pitjor cas possible per a una llavor: no
una llavor dolenta, sinó una llavor constant.

**I el mateix IDF porta la resposta per a un sistema que no vol la ràdio encesa**: `bootloader_random_enable()`
(`bootloader_support/include/bootloader_random.h`), que el capçal descriu com *«Enable an entropy source for RNG if RF
is disabled»* i que, en paraules seves, barreja soroll intern de l'**ADC (SAR)** dins del generador; diu també que
**es pot fer servir des del codi de l'aplicació, al principi de tot**, i que s'ha de desfer amb
`bootloader_random_disable()` **abans que el RF, l'ADC o l'I2S s'inicialitzin**.

Per això la banda (`lib/pal_esp32/src/pal_esp32.cpp`) fa **una finestra d'un microsegon a l'arrencada**, dins de
`pal::init()` i abans de qualsevol altra cosa de la placa:

1. `bootloader_random_enable()`,
2. `esp_fill_random()` de **vuit bytes**,
3. `bootloader_random_disable()`,

i el resultat es barreja amb `esp_timer_get_time()` —dos arrencades de la mateixa placa són dos moments diferents— i
passa a un **xorshift32** propi, que és el que respon `ISystem::random()`. El remenat no és decoració: si el xip
repetís un número, el que respon la banda **no** el repeteix (`docs/20`). La finestra va a `pal::init()` i no a la
primera crida de `random()` precisament perquè la documentació mana que l'ADC no s'hagi inicialitzat quan la font
d'entropia està encesa, i al Paper **l'indicador de bateria és un ADC** (GPIO35, vegeu la fitxa): la primera lectura
de la bateria arriba després i no hi té res a veure.

**I amb la ràdio encesa el número és del xip** (0.178.6): `esp_random()` és de debò **mentre el Wi-Fi o el Bluetooth
estan encesos**, perquè l'entropia és el soroll de l'etapa de RF, i el que respon la banda és aquest número i no el
xorshift quan el driver diu que la ràdio està encesa (`radio_is_up()`, `esp_wifi_get_mode()` diferent de
`WIFI_MODE_NULL`). Cada paraula del xip **també remena l'estat del remenador**, o sigui que la seqüència que respon
quan la ràdio es torna a apagar no és la que es va sembrar a l'arrencada. Amb la ràdio apagada, el xorshift de sempre.
Val a dir què és i què no: amb la ràdio encesa les paraules són impredictibles i serveixen per a un joc, un color o
una sal; **no** són una font criptogràfica (no hi ha estimació d'entropia ni salut de la font) i per a claus de debò
caldria un TRNG certificat o el generador del xip llegit amb una DRBG al damunt.

**I l'última paraula que la placa ha dit es queda a la memòria del RTC** (0.178.8): `RTC_NOINIT_ATTR` hi posa un bloc de
setze bytes —una màgia, l'estat, un comptador d'arrencades i un checksum— i la llavor de cada arrencada es remena amb
ell, o sigui que **dues execucions de la mateixa placa no poden compartir seqüència encara que la font d'entropia
respongui el mateix dues vegades**, que és l'avaria que aquest bloc existeix per tancar. És la mateixa memòria que el
fitxer `/rtc` (`docs/70`), escrita **sense tocar la flash** —que es gastaria amb una escriptura a cada arrencada— i
invisible per a les apps, perquè és de la banda i no un fitxer del disc. **Què sobreviu i què no, sense embuts**:
sobreviu a un reinici, a un pànic i a un son profund; **no** sobreviu a treure el corrent, i llavors l'arrencada torna
a començar amb el soroll de l'ADC i el rellotge, que és exactament el cas pel qual existeix la finestra. **Al Paper, el
RTC que porta pila és el BM8563 i aquell només guarda l'hora**: la pila de botó alimenta el rellotge i no el domini RTC
del xip, i per això el bloc no hi és a dins. Un bloc que sobrevisqués al corrent voldria dir NVS o una pàgina de flash
—que es gasten— o una memòria ferroelèctrica com la de l'ATOM, i no s'ha fet: el que cal protegir és que dues
arrencades no s'assemblin, i per a això n'hi ha prou amb el que hi ha.

**El que no es fa**: no s'encén la ràdio **només** per tenir números. Costa desenes de mil·lisegons i mil·liampers, i
aquest sistema apaga el Wi-Fi quan no té feina (docs/75); l'ADC fa la feina de la llavor en un microsegon. Però quan la
ràdio ja és encesa per una altra cosa, no costa res preguntar-li. **I no es pot fixar una llavor en una placa**:
`set_random_seed()` és un no-res a la banda d'ESP32, perquè un firmware que pot fer repetir les seves seqüències és un
firmware les claus del qual es poden endevinar (docs/20).

### El bus ha de deixar que el xip aguanti el rellotge (mesurat l'1/11)

Un xip de la I2C pot **aguantar la línia del rellotge a baix** mentre pensa, i això és
clock stretching: el mestre ha d'esperar i no pot comptar-ho com una avaria. El driver
d'aquest IDF (**v4.4.6**, el que enllaça el build; ho diu `tools/sdk/versions.txt` del
paquet del framework) hi posa un sostre per defecte a `i2c_ll_cal_bus_clk`:

```c
clk_cal->tout = half_cycle * 20;   // deu cicles de bus
```

A 100 kHz i 80 MHz d'APB són **8 000 cicles = 100 µs**. El SHT30, amb clock stretching i
repetibilitat mitjana, aguanta el rellotge fins a **6 ms**: cinquanta vegades més. La
conseqüència, a la placa:

```
i2c: read of 44 failed (ESP_ERR_TIMEOUT)
  env  no
```

i, a més, el driver **reseteja el bus sencer** quan això passa (`i2c_hw_fsm_reset`), que és
per què la resta de xips de la I2C (el rellotge, la FRAM) van seguir funcionant i el sensor
no hi era enlloc. La 0.10.1 fixa el sostre al **màxim del registre**, `0xFFFFF` cicles =
**13,1 ms a 80 MHz**, amb `i2c_set_timeout()` **després** de `i2c_param_config()` (que és qui
escriu el sostre de deu cicles). Dues notes que això deixa lligades:

- **la repetibilitat mitjana és el que hi cap**: l'alta és de **15 ms** i no passaria del
  sostre; per això el driver demana `0x2C 0x0D` i no `0x2C 0x06` (docs/50, `esp32/sht30.h`);
- **el sostre se sobreviu a un reset de bus**: `i2c_hw_fsm_reset` desa i torna a escriure el
  temps límit, o sigui que un timeout no el deixa baix per sempre.

**Comprovat a la placa l'1/11 amb la 0.10.1**: `caps` diu `env yes` i `env.read()` dona
`21.1 C 63.5 %` dues vegades seguides, sense cap línia `i2c:` al log (docs/95, E-5).


### El CS no es queda baix sense el bus bloquejat (mesurat l'1/11)

El panell no és un dispositiu qualsevol del bus de la targeta: la seva trama és **un prefix i el
seu mot amb el CS baix entre tots dos**, i el controlador vol mirar la línia BUSY entremig. Amb
`spi_device_transmit()` això es fa amb `SPI_TRANS_CS_KEEP_ACTIVE`, i l'IDF **el refusa** si el
dispositiu no ha bloquejat el bus abans (`spi_master.c` de la v4.4.6, dins `spi_device_queue_trans`):

```c
/* Even when using interrupt transfer, the CS can only be kept activated if the bus has been
 * acquired with `spi_device_acquire_bus()` first. */
if (host->device_acquiring_lock != handle && (trans_desc->flags & SPI_TRANS_CS_KEEP_ACTIVE)) {
    return ESP_ERR_INVALID_ARG;
}
```

La conseqüència a la placa és una línia que enganya, perquè parla del bus i no del que passa:

```
panel: SYS_RUN did not go out: bus refused the prefix (busy reads 1) (no panel)
```

El `busy reads 1` és la meitat bona de la notícia —el panell hi és— i el `refused the prefix` és
`ESP_ERR_INVALID_ARG` per la regla de dalt. El driver ara fa el mateix que el de la targeta SD:
`spi_device_acquire_bus(handle, portMAX_DELAY)` abans de la primera transacció que ha de deixar el CS
baix, i `spi_device_release_bus()` quan la trama s'ha acabat. Tres coses més que la placa ha ensenyat
el mateix dia:

- **el rail del panell vol un segon, i només el fred el paga** (0.190.22): `M5EPD::begin` encén GPIO23 i
  espera **1000 ms** abans del primer mot. Amb 100 ms la línia BUSY encara llegeix baixa i el handshake es
  rendeix a `SYS_RUN` (`M5EPD_Driver::begin` no prem cap reset: el seu `rst` val `-1` de sèrie). **I un
  panell que ja és calent no torna a pagar-lo**: `It8951::begin` pregunta la línia BUSY abans de
  `power_on()`; si és alta, arma el controlador sense ciclar el rail, i els vint mots del `GetDeviceInfo`
  són els que refusen un `ffff`. El segon només el paga un vidre fred —la bateria, el `poweroff`—; un
  reinici o un despert que ha conservat el rail s'estalvien el segon (docs/60);
- **un sol preàmbul de dades per trama, i després els bytes tal com són**: el fabricant posa un
  `0x0000` davant de cada mot (`write32(0x0000FFFF)` a `Clear()`), però **aixeca el CS a cada parell de
  mots** i el controlador es resincronitza en aquell flanc. Amb el CS aguantat tota la fila —que és el
  que fa aquest driver— un segon preàmbul es llegeix com dos píxels més, la fila desborda la següent i
  la pàgina surt **torçada** (mesurat a la placa l'1/11, docs/95 E-7). Dins d'una trama: un `0x0000` i
  el raig de bytes de la superfície, sense res entremig, en trossos de fins a 2000 bytes (el sostre del
  bus són 4000);
- **cada pas diu el seu nom**: les quatre maneres de fallar el handshake (busy baixa, bus que no
  bloqueja, escriptura refusada, lectura que no torna) donen quatre línies diferents, perquè endevinar
  entre elles costa un flashatge cada cop.

**I les adreces dels registres són sumes, no números.** `utility/IT8951_Defines.h` del fabricant les
escriu com a `IT8951_MCSR_BASE_ADDR + 0x0008` i `IT8951_DISPLAY_REG_BASE + 0x0224`, i això dona
**`LISAR` a 0x0208 (mot baix) i 0x020A (mot alt)** i **`LUTAFSR` a 0x1224**. Escriure-hi `0x0200` —que
és `IT8951_MCSR`, un registre d'estat del convertidor de memòria— deixa la imatge a l'adreça per
defecte del controlador mentre `DPY_AREA` en pinta una altra, i al vidre surt una pàgina **torçada**
(mesurat a la placa l'1/11, docs/95 E-7).


### El buffer és del sistema, i l'app dibuixa a la seva vista (1/11)

El vidre té **un sol buffer** i és del sistema: el del driver (`It8951::image_`, 253 KB a la PSRAM).
Una app **no hi arriba**: dibuixa a un **canvas propi** (`kernel/ui.h`) que el sistema li fa quan
arrenca, i `ui.present` és el que compon el rectangle que ha canviat sobre el buffer del sistema i
demana el pintat. Tres coses que això dona, i cap és cerimònia:

- **el sistema pot ser l'amo del vidre** sense que cap app ho sàpiga: una rotació, la barra o una
  segona vista són canvis d'un sol lloc;
- **una app no pot treure una altra del vidre** per accident, perquè no toca la memòria que es pinta;
- **`ui.resize` i la rotació passen pel mateix forat**: el sistema torna a fer el canvas, blanc, i
  avisa l'app amb `on_resize(width, height)`, que és qui sap què hi havia d'anar. `ui.rotation(n)` fa
  les tres coses alhora —el vidre, la barra i els dits— amb el mateix valor (docs/50, «La pàgina es
  gira en software…») i la conversió dels dits és a `touch.cpp`.

### El log dels conductors, i el que es compta (1/11)

**Un conductor no escriu frases soltes a la consola.** Formatega la línia amb `hal::logf(level, tag, fmt,
...)` —`[I][PANEL] 540x960 turned 270 (glass 960x540), …`— i la deixa a un *sink* que el nucli instal·la:
d'aquesta manera la línia d'un conductor i la del nucli són la mateixa cosa al mateix cercle, i el
conductor no ha de saber que el nucli existeix (docs/30, docs/85). Abans de la 0.20.0 eren **trenta-vuit
`printf`** amb el prefix escrit a mà dins del text; ara la lletra de nivell i l'etiqueta les posa el
format, i una línia que no porta etiqueta no compila.

**I el cercle té un llindar** (0.190.89, l'amo: *«Afegeix "Log level" a Settings->System Amb els nivells de log, per defecte Debug (com la
comanda log)»*). `debug`, `info`, `warn` o `error`, i **el filtre és a la porta única del registre** —la funció que rep la línia abans del
cercle—, o sigui que el mira el mateix lloc per a un conductor, per a `log_printf` i per a una frase: el nivell és el segon byte de la
línia (`[D]`, `[I]`, `[W]`, `[E]`), que és la forma que el format dóna a tot el que escriu aquest sistema, i una línia que no té aquesta
forma és una frase de `log_say` i passa sempre, perquè una frase és una resposta a una persona i no una traça. **El de sèrie és `debug`**,
que és el que el sistema ha fet sempre; el llindar es desa (`cfg loglevel`, NVS) i s'aplica a l'arrencada, i la línia del boot el diu al
costat del teclat (`… keyboard qwerty, log debug, boot boot …`), perquè una placa amb el registre callat no s'ha de veure igual que una
sense res a dir (docs/30, docs/60).

**I el que es compta a la porta** (docs/30). El repàs és aquest, i és el que diu quina fila de `stats`
paga cada cosa:

| Dispositiu | Crida | Es compta a |
|---|---|---|
| `IStorage` | `stat`, `list`, `space`, i obrir/llegir/escriure/cercar/tancar/esborrar/renombrar | **una fila per unitat i porta**: `flash.read`, `sd.read`, `nvs.write`, `rtc.stat`, `fram.list`… |
| `ISurface` | `flush` | `glass.flush` (totes les pintades) |
| | `flush` d'un mode que neteja (`gc16`, `gl16`, `glr16`, `gld16`) | `glass.gc16` (les lentes, les que treuen el fantasma) |
| | `idle` | `glass.idle` |
| | `set_rotation` | `glass.flush` — un gir torna a fer la imatge i envia la pàgina sencera |
| `ITouch` | `read` | `touch.read` |
| `IClock` | `epoch_ms` | `clock.now` |
| | `monotonic_ms` | `clock.mono` — **també és el xip**, i el botó, la llum i la ràdio el demanen cada torn |
| | `arm_wake`, `disarm_wake`, `last_wake` | `clock.wake` |
| `IInput` | `pressed`, `held_ms`, una vegada per torn | `keys.read` |
| `ILed` | `fill`, `pixel`, `show` | `led.show` |
| `IImu` | `read` | `imu.read` |
| `ISensor` | `read` | `env.read` |
| `IPower` | `battery` / `sleep` / `set_cpu_mhz` | `power.battery` / `power.sleep` / `power.cpu` |
| `IKeyValue` | `get`, `set` (i l'`erase`) | `kv.get`, `kv.set` |
| **La PSRAM** | un bloc demanat o donat (`pal::extra_memory`) | `psram.alloc`, `psram.free` |
| **El nucli** | un torn sencer | `kernel.loop` |
| **L'intèrpret** | un torn d'una app, i què se'n va en codi de l'app | `lua.run`, `lua.own`, `lua.call` |
| `INet` | escaneig, connexió, desar i oblidar la xarxa | `net.wifi` |
| | una pàgina | `net.http` |
| | l'hora | `net.ntp` |
| `IBluetooth` | encendre la pila, per qualsevol de les dues portes (`start`, `host_on`) | `radio.up` |
| | un escaneig | `radio.scan` |
| | lligar-se a un aparell (`pair`, i `reconnect` d'un de conegut) | `radio.pair` |
| | una tecla enviada (`tap`) | `radio.tap` |
| **El nucli** | obrir una app: l'intèrpret i el primer torn | `app.start` |

**El que no es compta, i per què**: `count()`, `width()`, `height()`, `caps()`, `rotation()`,
`max_value()`, `face`/`spot`/`kind`/`group`, `last_error()`, `wifi_state()` i `prov_provisioned()` són
camps en memòria del conductor o de la placa, no viatges al maquinari: comptar-los ompliria la taula de
files que sempre costen zero i amagaria les que no. Al ràdio li passa igual amb `state_word()`, `name()`,
`host_connected()` i `host_is_up()`, que són preguntes a la memòria de la pila.

**I una fila que només hi és si la placa ho pot fer** (0.190.199): `radio.up` no surt en una placa sense el Bluetooth al build, i
`radio.scan`/`radio.pair` no surten en una que no faci d'amfitrió. Un zero que vol dir «aquesta placa no ho té» i un zero que vol dir
«no s'ha fet mai» no es poden escriure igual, i `available()` és la porta que els separa.

El conductor del panell no compta les seves crides una a una: el compte el porta el nucli, que és qui sap
de qui és la crida i qui ho ha de poder ensenyar amb `stats` (docs/75).

**I el `idle()` que no deia la veritat** (1/11, 0.19.2): el controlador **no es marca ocupat en el mateix
instant** que rep la comanda de pintar, i una pregunta feta un mil·lisegon després llegia zero amb la
pàgina encara per començar. Dues conseqüències, totes dues dolentes: una app que mesurava deia «0 ms», i
un `present` de dues qualitats podia enviar el segon pintat a sobre d'un primer que no havia començat. El
conductor guarda ara **quan es va demanar el pintat** i no diu que s'ha acabat fins passats **20 ms**
(`kEngineStartMs`), que és una **guarda i no una mesura** —ningú no ha cronometrat quant triga el motor a
marcar-se ocupat, i el número només pot fer la resposta més tard, mai més aviat—. Es nota igual a `idle()`
i a l'espera del pintat anterior, perquè els dos fan la mateixa pregunta.

**I una cosa que el vidre ha dit i que el full de dades no diu** (mesurat a la placa l'1/11, docs/95
E-7): amb la imatge de quatre bits, **`du` pinta però no neteja** i **`du4` i `a2` no van pintar res** —el
`present` responia `true` i el vidre es quedava igual—. Per això el camí que es fa servir és **pintar amb
`du` i esborrar amb `gc16` sobre la mateixa regió**: el blanc torna net i només costa la regió.

El canvas és **4 bits per píxel amb el mateix empaquetat que el vidre** (un byte per a dos píxels, el de
l'esquerra al nibble alt), o sigui que compondre és una còpia per files i no mig milió de píxels un a un:
és el que fa el `blit` que el HAL va afegir a `ISurface` (docs/50).


### El control de danys: què s'ha tocat, i amb quina qualitat (1/11)

Cada dibuix d'una app deixa una anotació: **la regió i la qualitat que vol** (`du`, `gc16`, la que
sigui). El sistema en guarda fins a **vuit**, ajunta les del mateix mode que es toquen (a dos píxels) i,
quan `ui.present` arriba, pinta **una regió per mode**. Tres números que això fixa:

- **una pàgina d'un sol mode és un sol pintat**, i un canvi petit (el dígit d'un rellotge) és una regió
  de 20 × 30 píxels i no la pàgina sencera;
- **una app que dibuixa més de vuit regions** abans de presentar-les les veu convertir-se en una de sola
  amb la qualitat més forta de les que hi havia, i ho pot saber amb `ui.damage()` abans de pagar-ho. **El
  `gc16` que hi havia** (fins a la 0.179.4) feia que tota pàgina de més de vuit controls es convertís en el
  pintat que fa el flaix sense que ningú l'hagués demanat; ara qui decideix és el `present` (vegeu a sota).
  **I aquesta regió gran inclou la peça que acaba d'arribar**: la primera versió suposava que la peça
  nova ja queia dins del que hi havia i la llençava quan no era veritat, o sigui que vuit peces a dalt i
  una a baix es pintaven com una regió de 430 files i la de baix es quedava per pintar (trobat per la
  suite nativa l'1/11: esperava 510);
- **les coordenades són de la vista i el vidre en vol unes altres**: la traducció es fa **en un sol
  lloc** (`ui.cpp`, dins de `paint`), sumant el lloc on el sistema ha posat la vista i tallant el que
  queda fora del panell. Una vista no és el vidre: pot ser més petita i estar en un altre lloc.

**La regió es guarda en nibbles sencers i el dibuix és exacte al píxel.** Un byte porta dos píxels, o
sigui que una regió que comença o acaba en un píxel senar parteja un byte amb el seu veí: la regió
s'emmotlla cap al byte sencer —així la còpia és byte per byte i no píxel a píxel— i el que hi ha a la
vora és el píxel del canvas mateix, que és la veritat de la vista. Per això `fill_rect`, a `ui.cpp` **i al
driver del panell**, escriu els dos extrems nibble a nibble: pintar el byte sencer pintava el veí, i el
text de la barra —que és una tirada de rectangles de cada caràcter— engreixava una columna de píxels a
cada lletra (trobat per la suite nativa l'1/11: un rectangle a `x = 101` pintava el píxel 100).

**I el controlador només pinta un rectangle que comenci a la columna 0 de la seva memòria** (0.118.7, mesurat a la
placa amb el log de la 0.118.6): la splash (`0,0 960x540`) i la barra a l'arrencada (`0,0 48x540`) pujaven al vidre, i
**totes** les altres —la pàgina d'`images` a `48,0 912x540`, els seus quatre controls a `56,12`, `484,12`, `616,12` i
`876,12`, el rellotge de la barra a `4,104`— el controlador les **acceptava i no pintava res**: carregava una imatge que
no era la que ensenyava i al vidre hi tornava la pàgina d'abans. Un rectangle amb `x ≠ 0` no cobreix la fila sencera de
la imatge, i aquest controlador no la camina. Des d'aquesta versió **la càrrega i el pintat comencen sempre a la columna
0** del vidre —els píxels entre la vora i el canvi es paguen amb el canvi, i els de la barra són a la imatge del driver,
o sigui que repintar-los és repintar la veritat—, i **un pintat que neteja neteja tot el vidre** quan ja cobria mig
panell o més (la splash i la primera pàgina d'una app); els que només mouen un número demanen `du` i no canvien.

**I aquell mesurament no era net** (0.179.16): la mateixa arrencada tenia un segon error, trobat l'endemà —el
panell no es tornava a seleccionar després de la splash (0.118.9)—, i **totes** les pintures posteriors a la
primera fallaven fos quin fos el seu rectangle. **La prova és l'altre projecte d'aquesta placa**: PaperOS porta
setmanes pintant caixes arbitràries en aquest mateix panell amb `LD_IMG_AREA` i `UpdateArea` amb el rectangle de
debò i res més (`src/plat/m5epd_hal.cpp`), i l'única precaució que hi posa és **arrodonir a quatre** —la x, i la
y quan el marc és el del panell, que és el nostre cas perquè aquest driver gira en software—. Des d'aquesta versió
**l'àrea és el requadre del canvi i comença on és el canvi**. No és un detall: la pàgina va girada 90°, o sigui que
l'x del vidre és la y de la pàgina, i forçar la vora de l'esquerra volia dir «des de dalt de la pàgina fins al
canvi»: una cel·la del llançador costava una **columna de la pàgina** —168 px a la primera fila i 652 a l'última,
contra els 107 que té la cel·la (mesurat a la placa l'11/11)—. `panel [edge|box]` diu què fa aquest vidre i ho
canvia, i `edge` és la tornada enrere sense flashejar si un pintat no aparegués mai (docs/30).

#### La qualitat d'un `present`: la del que ha canviat (0.179.5)

L'amo, amb el codi al davant: *«Comptant que totes les apps comencen amb un panell net i un buffer net. Perqué
totes refresquen amb tanta qualitat quan no fa falta? usa sempre el mode necessari adequat per els canvis del buffer
que es volen pujar a l'eink»*. Tenia raó i el comptador era el pitjor: **cada app demanava `gc16` a cada pàgina**, i
`gc16` és la passada que fa quatre flaixos, sobre un vidre que el sistema ja havia rentat abans de deixar-li el
paper. El que fa ara el sistema:

- **una pàgina és un sol pintat** (0.179.5): si el que ha canviat cobreix mig vidre o més, o són quatre caixes o
  més, es pinta d'un cop —el panell pinta una caixa cada vegada i cada passada espera la seva tinta, o sigui que
  quatre caixes són quatre passades per una pàgina—; **dues caixes són dues**, perquè el cercle que marxa i el que
  arriba no es toquen i ajuntar-los pintaria l'aire del mig (0.177.4). Això també val per al present del focus
  (`present_each`), que abans podia pintar la pàgina sencera en cinc passades quan una app demanava `ui.focus()`
  abans del primer `present`;
- **i `ui.present(mode)` tampoc no ajunta el que no es toca** (0.179.57): `present_all` és el present amb una
  qualitat per a tota la pàgina, i feia una sola caixa amb **totes** les regions pendents —la unió de dues caixes
  que només comparteixen aire és una caixa que també cobreix el que ningú ha canviat—. Al teclat de l'editor això
  era `paint 6,54 534x602` per una lletra i la línia del peu, i ara són dues passades de `532x74` i `528x28`. El
  que sí que ajunta és el que es toca, amb el mateix marge de dos píxels que `damage_add`, i **una pàgina que es
  deu sencera continua sent una sola regió** (la rentada de `gc16`, que és una passada i no quaranta);
- **la qualitat és la que demana la tinta**: `gl16` —setze nivells i cap flaix— i `gc16` quan el panell ha rebut
  tantes passades que li queda fantasma. El pressupost de fantasma és **el de passades i no el de caixes**: es
  compten les passades que el vidre ha rebut des de l'última rentada (`kManyPaints`, 32) i no els rectangles amb
  què s'ha dibuixat la pàgina, perquè quaranta paraules són una pàgina i quaranta passades són quaranta taques;
- **i el gir d'una pàgina no nomena cap mode** (0.189.2, l'amo: *«és una puta llista de text blanc i negre, la llista
  no decidirà a quina qualitat pintar-se, ho faran els elements de la llista un per un»*). El gir d'una `ui.list` i el
  d'una `ui.icon_grid` deien `gl16` i la caixa sencera es pintava amb aquest mode, trepitjant el que cada fila havia
  demanat: la llista de l'`about` —25 files de lletres— pagava **450 ms i cap flaix per cada swipe** quan la seva
  tinta és de dos nivells. Ara el gir no nomena res i el sistema fa el que ja deia la regla: **la més forta de les
  qualitats que les regions han nomenat**, i si no n'ha nomenat cap, la de la tinta del que ha canviat
  (`cleaner_for`: `a2` per a text, `gl16` per a uns quants grisos, `gc16` per a una fotografia). **Mesurat a
  l'emulador** (vidre de 50 ms, `about`): el gir era `paint 20,312 500x580 mode 3 gl16` i ara és
  `paint 20,312 500x580 mode 7 a2`;
- **i l'única cosa que es queda de la regla vella és el perill que aquest panell va mesurar** (0.189.2): una passada
  de dos nivells **de la vista sencera** va deixar el motor sense imatge —`blit 0,48 540x912` i `LUTAFSR` sense
  llegir en 3006 ms, la 0.179.64—, o sigui que un dany que és la vista sencera continua pagant `gl16`
  (`the_damage_is_the_whole_view`). La caixa d'un control no és la vista: mig vidre de lletres va amb `a2`, i això és
  el que **s'ha de confirmar a la placa** amb la llista de l'`about` a la mà;
- **una qualitat que l'app va nomenar es respecta**: `ui.rect(…, 'gc16')` és l'app dient què necessita la seva
  tinta, i una regió que no en porta és d'un control que es dibuixa amb `du`, que és el barat i no una promesa
  sobre el panell (`Damage::named`). El `present` amb `mode` no canvia: el que diu l'app és el que va al vidre;
- **i el present que fa el sistema tampoc no la sobreescriu** (0.179.41): el cercle que es mou, el control que
  deixa anar i el valor que ha canviat es pinten amb `present_each`, que abans escrivia el seu mode a **totes** les
  regions. El resultat a la placa va ser el que l'amo va veure i va preguntar —*«Perqué l'editor fa tants
  refrescos i a aquesta qulitat???»*—: el primer toc a la pàgina de l'editor pintava el **seu quadre de document
  sencer** (550 dels 912 píxels d'alt, o sigui més de mig vidre) amb un `gl16` de 450 ms i un flaix, sobre el `du`
  de 120 ms que l'app havia demanat pel nom. Ara una regió que ha nomenat la seva qualitat la conserva, i la que no
  en porta rep la passada del present;
- **i la passada del present és `a2` i no `gl16`** (0.179.41): 290 ms contra 450, i la forma d'ona de dos nivells
  és la que té la tinta d'un cercle i d'una cara premuda. Una pàgina que un present ajunta es queda amb la qualitat
  més forta que l'app va nomenar, i només pren la del present quan l'app no en va nomenar cap;
- **el rentat entre dues apps compta passades** (0.169.2 i 0.179.5): `cleaner_for` mira els nivells de la pàgina i
  el pressupost de passades, i el que abans comptava caixes feia que tota pàgina de text arribés a les trenta-dues
  i s'emportés un `gc16` entre app i app. Amb el comptador de passades, una pàgina de text es renta amb `a2` i una
  de grisos amb `gl16`;
- **la imatge de l'arrencada és l'excepció que el sistema diu** (0.179.5): la splash pinta el vidre sencer i la
  seva tinta no ha passat per la pàgina, o sigui que la primera pàgina que la tapa es deu **sencera i neta**
  (`ui::owe_the_page()`, el mateix camí que quan una app torna una vista enrere). Abans això ho deia el `gc16`
  que cada llançador escrivia a la primera línia de la seva pàgina; ara ho diu el sistema, que és qui sap què hi
  ha al vidre.
- **i la primera pàgina d'una pàgina nova va al vidre d'una passada** (0.190.28, l'amo: *«Perqué l'app device_lock dibuixa item
  per item a la pantalla? També ho he vist a "Broken App Test"»*): `paint_root` envia **una passada de tinta per caixa**, i les
  caixes d'una pàgina que s'acaba de construir no es toquen mai —cada control té el seu forat—, o sigui que la pàgina del
  Broken App Test eren **vuit `gc16` de 470 ms** (3,7 s per una pàgina que surt de cop) i la del pany cinc. `present()` ara
  ajunta les caixes en una sola regió **quan aquesta és la primera passada de la pàgina** (`g_updates == 0`, el comptador de
  passades de tinta, que torna a zero cada vegada que la pàgina es dona o un rentat sencer hi puja). La resta de la vida de la
  pàgina segueix amb les seves caixes: una animació vol enviar només el que ha canviat (docs/30, docs/50, docs/95);
  **i només si tots els forats són la mateixa tinta** (0.190.61, trobat per la suite el 20/11): ajuntar-los pren la qualitat
  més forta, o sigui que una foto que demana `du4` i la línia de text que demana `gc16` haurien pujat juntes amb el mode del
  text i la foto hauria perdut el seu. Dues qualitats són dos pintats, i és el que `test_two_qualities_are_two_paints` diu;
- **i un deute sencer ja és el rentat** (0.190.27): quan el sistema deu la pàgina —un despert per una alarma que aixeca una
  app, la imatge d'una splash—, el primer present de l'app la pinta **sencera i neta** (`present_all(kGc16)`), o sigui que
  rentar la pàgina blanca a `attach` era pagar dues vegades el mateix vidre: al log del 19/11, `799 ms` d'un `gld16` de blanc
  i tot seguit `782 ms` del `gc16` de l'app. És el mateix argument que `attach_under_a_picture` ja feia servir, i el que es
  mira al `stats` és el `boot` d'una arrencada per alarma, que ha de baixar uns vuit-cents mil·lisegons (docs/30, docs/95);
- **i el deute és la vista i no les caixes de la pàgina** (0.179.53): `present_all` ajuntava el dany que hi havia i
  no n'afegia cap, i una pàgina que el sistema ha donat blanca fa gratuït el `ui.clear(15)` de l'app (0.168.0) — o
  sigui que l'app que torna una vista i no ha dibuixat res demanava una pàgina sencera, no trobava cap regió i el
  vidre es quedava amb la targeta del panell a sobre. Ara la passada que paga el deute marca la vista sencera amb la
  qualitat que li han donat, i les caixes que hi havia es descarten perquè la pàgina les tapa totes.
- **i el deute es pot deixar sense pagar per pintar-hi a sobre** (0.189.38, l'amo: *«així es queda l'splash amb la
  barra de progrés que creix mentre l'app carrega completament»*): el deute és el que fa fora la imatge de
  l'arrencada, o sigui que una app que vol una barra de progrés damunt del seu propi splash no podia fer servir
  `ui.present()` —pintava la pàgina blanca al primer pas—. `ui::present_over()` compon la pàgina igual i posa al
  vidre **només les caixes** del que l'app ha dibuixat des de l'últim present, amb el deute sencer encara pendent per
  al `ui.present()` del final, que és el que el paga amb `gc16` i ensenya la pàgina de l'app sencera i neta.

**Mesurat a l'emulador, canviant de la pantalla d'inici a una app**: el que era un `gc16` de 540×912 (la rentada)
i un `gc16` de la pàgina és ara un `a2` de 540×912 i un `gl16` de la pàgina; l'arrencada del llançador amb deu
apps passa de vint `gc16` de dues caixes a vint `gl16` de dues caixes, i la pàgina d'`about` —cinc caixes— de cinc
pintats a un.

**El torn es paga una vegada, i no una vegada per regió** (0.190.141 i 0.190.142, l'amo: *«tot el que s'ha après, s'ha
d'aplicar al interficie UI, dibuixar més eficientment els controls»* i, el dia següent, *«device_lock pinta un per un¿? No
entenc perqué... altres apps fan igual, pinten un per un»*). El control de danys de dalt suposa que **pintar menys píxels
costa menys**, i a la pràctica no és així enlloc d'aquesta casa: el preu d'una pintada és **la tinta del mode**, una espera
de 120 ms (`du`) a 450 ms (`gc16`) que es paga sencera encara que la caixa sigui de tres píxels, i al panell del T5S3 ni
tan sols mira l'àrea, perquè el render d'epdiy envia les 540 files sempre (una franja de 48 files costa els mateixos
**390 ms** que la pàgina sencera; mesurat, docs/95). O sigui que sis regions del damage no són sis sisenes d'una pintada:
són **sis pintades**.

Mesurat a l'emulador amb `--run device_lock`, un sol `ui.present('gl16')` en feia sis —les dues frases, els tres punts i el
candau—, perquè `paint_root` pinta **una regió per regió** i les que no es toquen no s'ajunten mai. Ara, abans del bucle,
**el damage del torn s'ajunta en una sola regió** amb el mode **més fort** de les que hi entren: el net pinta el resultat
final de la ràpida i més, i sis `gl16` es pinten `gl16` i no `gc16` (a l'emulador, 483 ms contra 642). La pàgina del pany
passa de ~3 000 ms a 801. Dues coses no s'ajunten:

- **quan la unió faria escalar una ràpida a `gc16`** (set vuitenes parts del vidre, el llindar de sempre) **i hi ha menys de
  quatre regions** (`kJoinFrom`): tres `du` de 128 ms són menys que un `gc16` de 414, i ajuntar-les seria perdre;
- **quan hi ha una `a2`**, que és el mode del motor de vídeo i una altra manera d'escriure el vidre.

I dues coses més que van sortir dels tests i no del cap:

- **una unió que passa de vuit vegades l'àrea del que ha canviat no es fa** (0.190.143). Un dit a la cel·la de la vida i el comptador de
  l'altra punta són mig vidre d'unió amb `du`: en temps és més barat que dues passades i en tinta no és el que una persona vol veure, perquè
  deixa el fantasma d'una passada ràpida sobre mitja pàgina. El torn del pany —sis caixes, 2,2 vegades— entra; la cel·la amb el comptador
  —23 vegades— no;
- **el mode de la unió és el més fort dels que netegen, i no el de més rang de la taula**: `a2` té un rang propi i no és una rentada, o
  sigui que una franja que va demanar `gld16` i una peça que va demanar `a2` pugen com la que deixa el vidre com la pàgina. Ho va trobar
  `test_bar` amb la franja del títol pujant en `a2`.

El retry, els comptadors i el deute de pintada són exactament els que hi havia, perquè el bucle no canvia.

**I el log diu qui demana cada pintada** (0.190.142, l'amo: *«que he de buscar al log?»*). Hi ha set portes que acaben a
`paint_root` —`present`, `page` (la pàgina sencera), `over` (les caixes damunt d'una imatge), `wash` (la rentada en
enganxar una vista), `attach` (la vista nova sobre tinta que hi ha al vidre), `turn` (el repintat del pendent) i `due` (el
parpelleig del cursor)— i totes feien la mateixa línia. Ara `[D][UI] paint x,y wxh mode N <nom> (<porta>)` diu la porta, i
el que cal comptar al log és `[GLASS] flush`: **una línia per pintada de debò**, contra les línies `paint` de les regions.

I una cosa que la placa mana i que el codi no pot saltar-se: **el controlador pinta d'una en una**. Cada
`DPY_AREA` arrenca un motor de LUT, i el driver del fabricant espera (`CheckAFSR`) que l'anterior
s'hagi acabat —**i en surt netejant la bandera**, que és un **escriptura d'1** a `LUTAFSR` (0x1224), i no
només llegint-la. Això es va aprendre a la placa (0.118.4): el nostre driver la llegia i no la netejava mai, i
una bandera que es va quedar aixecada va deixar el vidre **sense cap pintat més** —el logotip de l'arrencada
puja perquè és el primer pintat d'un arrencada, i després ja no puja res: l'app s'executa i no es veu—. I **la bandera no baixa mai sola** (0.118.5, mesurat a la placa amb el log de la 0.118.4 a la mà): després de
**cada** pintat torna a estar a dalt sis segons més tard, o sigui que és un **latch** que el maquinari no neteja.
El que fa el codi del fabricant és **contestat-la** —una escriptura d'1 a `LUTAFSR`— **abans** del pintat, i no
llegir-la després; això fa ara el driver, al començament de `flush`. I el que espera són les dues coses que no
menteixen: la **línia BUSY** del panell, que té a zero mentre treballa, i **el temps de tinta del mode**, que és la
taula del fabricant (docs/95): **120 ms** per a `du` i `du4`, **290** per a `a2`, **350** per a `gl16` i `glr16`,
**450** per a `gc16` i `gld16`. L'espera només pot ser més llarga que el full de dades, mai més curta, i costa una
lectura de pin i un comptador. Guanyar-hi: la pàgina puja **sense cap sis segons d'espera** (docs/92 §33). Per això `It8951::flush` espera —amb un sostre de tres segons— si encara hi ha una
pintada en curs: **el primer pintat d'un `present` no espera mai, el segon sí**. L'alternativa era
enviar el segon damunt del primer i que el controlador l'ignorés, que al vidre es veu com mitja pàgina.

### Els noms dels modes: dos estan intercanviats, i el «60 Hz» no és d'aquest panell (14/11)

**Els noms de la taula de dalt són els de M5Stack, i dos d'ells estan intercanviats respecte del full de dades
d'E Ink** (E Ink 800-1101 REV01, «AF 16 Tone Grayscale 5-bit Waveform Flash File Spec», taula 1 i 2; el text és
copiat literalment a `M5EPD_Driver.h`). La numeració d'E Ink és: `0 init, 1 du, 2 gc16, 3 gl16, 4 glr16, 5 gld16,
6 A2, 7 du4`, i les descripcions del full diuen:

| Codi | Nom d'E Ink | Què fa | Temps a 85 Hz |
|---|---|---|---|
| 1 | `du` | de qualsevol gris a **només blanc i negre**, **molt ràpid i sense flaix** | 260 ms |
| 6 | **`A2`** | **ràpid i sense flaix**, pensat per a passar pàgines i per a **animació de blanc i negre** | **120 ms** |
| 7 | `du4` | ràpid com `du` i sense flaix, **quatre nivells** | 290 ms |

`M5EPD_Driver.h` posa els noms al revés: el valor **6** el diu `DU4` («120 ms, fast page flipping») i el **7**
`A2` («290 ms, anti-aliased text») —les descripcions són les de l'altre—, i M5GFX ho repeteix. **Aquest projecte
ho va copiar tal com era** (`hal.h`: `kDu4 = 6, kA2 = 7`), o sigui que el que aquí s'escriu `du4` és l'**A2**
autèntic (120 ms, sense flaix, per a animació de blanc i negre) i el que aquí s'escriu `a2` és el **DU4** (290 ms).
Sospita que creix: la mesura E-7 del 1/11 (docs/95) diu que *«`du4` i `a2` no van pintar res»* amb la imatge de
quatre bits —i l'A2 **vol** dades d'1 o 2 bits per píxel, que és el que la FAQ del controlador anomena el mode
1bpp (`UP1SR` bit 2, `BGVR` per a fons i tinta)—. **No s'ha canviat cap nom**: un reanomenament toca el HAL, mig
arbre i totes les proves, i el que es fa servir avui (`du`, mode 1) és correcte amb els dos fulls.

**I el «driver que no parpelleja posant el panell a 60 Hz» no existeix per a aquest controlador** (l'amo ho
recordava bé, però era un altre aparell): el **IT8951 no té cap registre de freqüència de quadre accessible per
l'amfitrió**. El `0x0004` que sembla un «TCON setting» és `I80CPCR` (mode Intel-80 i escriptura empaquetada) i tots
els drivers hi escriuen `0x0001`; el bloc `0x1000` que els drivers anomenen *«TCon registers»* és el de les taules
de LUT (`LUT0EWHR`, `LUTAFSR`…), i la freqüència viu **al fitxer de waveform** (WBF, offset `0x18`, `0x55 = 85 Hz`)
i, com a molt, a un camp del firmware del controlador (`SCCR`) sense cap ordre publicada. La història dels 60 Hz és
del **M5PaperS3**, que **no porta controlador**: el seu ESP32 escriu la vora del panell directament, i això és el
que diuen les notes pròpies d'aquest projecte (`OLD/PaperOS/notes/trampes-maquinari.md`). Aquí no hi ha camí de
programari per a això.

**I les tres maneres d'enviar la imatge, triables en calent** (0.189.66): el mode del controlador és una cosa i **com hi
arriben els píxels** una altra, i el driver ara les té totes tres amb `hal::FlushStyle`:

| estil | què fa | el que costa |
|---|---|---|
| `rows` | el camí de sempre: **una transacció d'SPI per fila**, amb el seu prefix i la seva vora de CS | **1 100 µs per fila** mesurats a la placa, contra els 216 que voldria el cable |
| `burst` | les files s'ajunten en trossos de **2 000 bytes** que van amb **un sol prefix i el CS aguantat** fins al final del tros | el cable: 800 ns per byte i quaranta microsegons per tros |
| `2bit` | el mateix que un burst amb **la meitat dels bytes**: la imatge baixa a quatre tons i viatja a `IT8951_2BPP` | mig cable —**i a la placa només un 17 % menys**, perquè el cable no és el coll (docs/95) |

**Es tria amb `panel flush rows|burst|2bit`** i no sobreviu a un reinici a propòsit: un estil que es queda i deixa cada
pàgina malament és una placa que s'ha de tornar a flashejar per tornar enrere. **El que s'ha de vigilar**: un prefix de més
amb el CS aguantat el controlador el llegeix com dos píxels i **la pàgina llisca** (mesurat l'1/11). El tros de 2 000 bytes
**viu a la PSRAM i no a la DRAM**: a la DRAM no hi cap —el linker va dir `region dram0_0_seg overflowed by 1 688 bytes`— i
el driver SPI ja copia cada transacció al seu buffer DMA.

**I la placa va dir que el model era fals, i després va dir per què** (0.189.68 i 0.189.69). Amb una pàgina sencera de
960 × 540 i la línia ja partida en dos:

| estil | cable | ajuntar les files | total |
|---|---|---|---|
| `rows` | 282 ms | 383 ms | 665 ms |
| `burst` | 229 ms | 433 ms | 662 ms |
| `2bit` | 111 ms | 441 ms | 552 ms |

O sigui: **el cable sí que és el que deia el model** (229 ms per a 259 200 B són 1,1 MB/s, un deu megahertz ben aprofitat, i
`2bit` en fa exactament la meitat), però **la meitat del que costa una pàgina no és el cable sinó ajuntar les files**: 433 ms
per a 518 400 píxels són **133 cicles per píxel**, que és exactament una **fallada de memòria cau de la PSRAM per píxel**. La
causa és la rotació: a noranta graus, una fila del vidre és una **columna** de la imatge, i el bucle la llegeix amb un salt de
270 bytes per píxel — cada lectura, una línia de memòria cau nova (518 400 × ~100 cicles / 160 MHz = 324 ms, que és el
número mesurat). **El que costa una pàgina no és enviar-la: és girar-la.**

I el preu d'una fila del camí de sempre queda mesurat de passada, dues vegades i amb el mateix resultat: **uns cent
microsegons de transacció per fila** (282 − 229 en una pàgina, 66 − 10 en una franja de 540 files). El `kRowUs = 1100` de
l'emulador era una inferència i era **deu vegades el que és** (docs/95, E-11).

**I el gir, fet a bocins** (0.189.70): el gir continua essent de programari i pel mateix camí, però les files d'un tros
s'ajunten **en una passada** (`hal::gather_band`, a `hal/gather.h`) en comptes d'una a una. Les files d'una banda són veïnes
en `x`, o sigui que **una lectura de trenta-dos bytes de la imatge en porta vuit** amb el format ample i setze amb l'estret, i
les fallades de memòria cau baixen de 518 400 a unes 65 000. La funció és **pura** —ni bus, ni panell, ni PSRAM— i té una
prova que compara la banda amb les seves files una a una: la pàgina ha de sortir igual i només ha de canviar el que es tarda
(docs/95, E-11). De passada, el tros del bus passa de 2 000 a **3 840 bytes** —vuit files d'una pàgina de 960 píxels a quatre
bits, setze a dos, i per sota dels 4 092 que caben en una transacció d'aquest bus—: una pàgina són 68 trossos i no 130.
**I la primera mesura de la banda va dir dues coses** (placa, 15/11): la pàgina amb `burst` va baixar de 662 a **537 ms**
(cable 216, ajuntar **321** —no els 100 que s'esperaven—) i, en canvi, el camí de sempre va **empitjorar**: 383 → **527 ms**
d'ajuntar, perquè també se'l va fer passar per la funció nova, que amb una fila de banda és més lenta que el bucle antic.
Dos arreglos, cap d'ells un canvi d'idea:

1. **El byte es fa al registre**: the first version kept an accumulator, a count and a place **per row of the band**, three
   arrays indexed by a variable —more memory traffic than the pixels they carried—. Now the `per_byte` pixels of a byte are
   read in a row and the byte is written once (docs/95).
2. **El camí de sempre també ajunta per bandes**: the sending is still one row per transaction —that is the style— but the
   rows come out of a band gathered in one pass, so the slow path is not slow because of the turn.

**I a la placa va acabar baixant a 99 ms** (0.189.75, docs/95): tres passos, i cap d'ells era el que semblava. El primer,
les files en bandes (433 → 321). El segon, veure que el número no responia al codi i
preguntar-ho **al rellotge** —318 ms a 160 MHz i 232 a 240, o sigui que era codi i no memòria—. El tercer, llegir el binari:
el bucle feia **35 instruccions i 13 càrregues per píxel**, vuit de les quals eren les variables que una lambda `[&]` captura
per referència, rellegides d'un punter a cada píxel. Sense lambda, amb els dos formats com a especialitzacions de compilació i
la imatge caminada amb punters: **11 instruccions per píxel i 99 ms**.

**El rellotge del bus es canvia en calent** (0.189.77): `panel bus` diu a quants megahertz van els píxels i `panel bus 20` ho
canvia, perquè el número que queda per mesurar no costi un flaix i una sessió per valor. El panell accepta de cinc a
vint-i-quatre; **no se'n recorda cap reinici**, com l'estil, i si el controlador deixés de contestar a un rellotge massa alt,
un reinici el torna a deu.

**I el bus no pot portar dos rellotges amb un sol CS** (0.189.82, i això és el que va deixar la placa sense despertar): the
attempt was two devices on the same bus —ten megahertz for the words, twenty-four for the image— and **it cannot work**, perquè
`spi_bus_add_device` **reserva una de les tres línies de CS del perifèric i la connecta al GPIO que li dones**
(`spicommon_cs_initialize(host, spics_io_num, freecs, …)`): the second device asked for the same pin and **the second routing
takes the pin away from the first**, so the panel's commands were never selected again and the board answered nothing at all.
El camí correcte, quan es torni a provar, és el del fabricant: **CS per GPIO** (els dos dispositius amb `spics_io_num = -1` i
la línia pujada i baixada a mà), que és com `M5EPD_Driver::WriteCommand` ho fa. **Mentrestant el bus va a deu megahertz i el
que es va guanyar amb les bandes i el bucle es queda**, que és de 662 a 313 ms de preparació.

**I el bus són dos rellotges i no un** (0.189.81, **retirat**): a vint-i-quatre megahertz les escriptures de píxels van bé i **les
lectures tornen brossa** —el panell es va creure de 270 × 480 amb la imatge a `0x010e010e`, i la pantalla es va quedar com
estava—, o sigui que el bus porta **un dispositiu per a les paraules a deu megahertz** (comandes, registres, el `GetDeviceInfo`
de l'arrencada) i **un altre per a la imatge** al rellotge que demani `panel bus`. És el que fa el driver de referència. I el
handshake es refusa si les seves quatre paraules són la mateixa, que és el que escriu un MISO que no arriba (docs/95).

**I el que quedava era el bus, i el bus es va pujar** (0.189.78): amb `panel bus` movent el rellotge en calent, la placa va
dir 214 ms de cable a deu megahertz, 136 a setze, 110 a vint i **84 a vint-i-quatre**, amb la pàgina ben pintada als quatre.
**L'SPI va a vint-i-quatre de fàbrica** i la preparació d'una pàgina queda en **182 ms** (84 de cable i 98 de gir) contra els
662 de què es va partir. **I l'última mica, la mida de la banda** (0.189.80): the rows of a band are neighbours in `x`, so a band of sixty-four rows is
what a thirty-two-byte line of the PSRAM's cache carries at four bits a pixel — with eight rows, seven eighths of every line
were thrown away. The gathering and the sending stop being the same buffer: thirty-two kilobytes to gather into, and four
thousand and ninety-two byte chunks out to the bus.

**I aquí s'acaba el que el driver pot fer**: amb 182 ms de preparació i 1 150 de tinta, el que domina
una pàgina és la tinta, i això ja no és un número d'aquest fitxer sinó de la qualitat que cada pintada demana.

**El tercer estil era un bit per píxel i no podia ser-ho** (0.189.67, corregit): el camp de format de `LD_IMG_AREA` té
**quatre valors i cap cinquè** —`IT8951_2BPP 0`, `IT8951_3BPP 1`, `IT8951_4BPP 2`, `IT8951_8BPP 3`, a `IT8951_Defines.h`
del fabricant—, o sigui que el `0` que s'enviava volia dir **dos bits per píxel** i el controlador llegia la meitat de la
imatge. I a sobre s'escrivia el format a `UP1SR` (0x1138), que és el registre de **paràmetres d'actualització** i no cap
registre de format: cap de les tres llibreries del fabricant hi posa mai un format. L'estil demana ara el que el controlador
té (`2bit`, amb la imatge baixada a quatre tons) i **no toca cap registre**. **El mode d'un bit continua essent una
pregunta oberta**, i la pista que en queda és la d'aquest mateix document: la FAQ del controlador l'anomena `UP1SR` **bit 2**
amb `BGVR` (0x1250) per als dos colors, que és un mecanisme diferent del camp de format —i que caldria provar amb una
escriptura de read-modify-write d'aquell bit, no amb el format sencer.

**I el que això ja diu a l'emulador, que modela els tres preus**: un frame de 64 × 64 costa **194 ms de present amb `rows`,
5 amb `burst` i 4 amb `2bit`** —o sigui que el coll passa a ser la tinta de `du`, que són 120 ms, i no el cable—. A la placa
el número s'ha de mesurar amb el log, i és la feina que queda del refresc ràpid (docs/95, E-11).

**I cada pintada ara diu què ha costat** (0.189.67): `display::present` mesura el rellotge abans i després de demanar la
pintada i escriu una línia per cada una,

```
[D][GLASS] flush du 194 ms (rows)
[D][GLASS] flush du 5 ms (burst)
[D][GLASS] flush gc16 1669 ms (rows)
```

que és **el que ha costat la crida** —la transferència del rectangle i la comanda, que es paguen en aquell moment— i no la
tinta, que ve després i la pregunta `idle()`.

**Però el número de la crida no compara els tres estils** (0.189.68, la placa el 15/11): una pintada **paga primer la
tinta de la pàgina anterior**, perquè el motor ha d'estar quiet abans de carregar-li una imatge a sobre, i això són fins a
més d'un segon. Es va veure de seguida: la mateixa franja de 48 × 540 va dir `1 661 ms (rows)` i `1 670 ms (burst)` —el
mateix número per a dos enviaments que no s'assemblen—, i aquell `stats` ho confirma des de l'altra banda
(`glass.flush` 10 crides, 964,8 ms de mitjana, 1,67 s la pitjor). El número que compara els estils és el que ara porta la
línia del **driver**, que surt per a cada pintada de qualsevol porta —també les de l'splash, que no passen per `present`—:

```
[I][PANEL] paint 0,0 48x540 mode 5 gld16 at 0x1236e0 (page 0,0 540x48, 540 rows of 24 B, 11 ms on the wire as burst, 1 223 ms of ink before it)
```

**`on the wire` és el que canvia amb l'estil** i `of ink before it` és el mateix per als tres.

**`LUTAFSR` és l'estat del motor de LUT i no la mesura de la tinta** (0.179.41): `0x1224` val `0000` quan cap
motor de LUT del controlador està corrent, i el log l'escriu a la **primera** lectura que contesta, amb els
mil·lisegons que han passat **des del pintat fins a la pregunta** —i no la durada del pintat—. Una línia com
`LUTAFSR 0000 3632 ms after the paint` vol dir que la pregunta s'ha fet tres segons i mig després d'enviar la
pàgina. El que la feia trigar tant era el conductor mateix: el mínim que s'espera abans de preguntar
(`measured_ms_`) s'aprenia d'una mesura que s'acabava quan el registre contestava, o sigui que una lectura que
el bus va retenir dos segons es desava com **dos segons de tinta** i, com que el número només creix, **totes**
les pàgines de la tirada esperaven això abans de preguntar un registre que hauria dit `0000` de seguida. Ara una
lectura que s'ha hagut de repetir no mesura res i el mínim après té un sostre de **1 200 ms**
(`kEngineFloorCeilingMs`): torna a decidir la resposta del panell i no el pitjor dia del bus.

**I la lectura que es feia just després del pintat no hi és** (0.179.41): era un debug de la 0.118.8 —la línia
`engine status read after the paint`— **el resultat del qual no s'usava** (només es deia si la lectura havia
funcionat), i com que `read_words` espera la línia **BUSY** abans de prendre un mot, aquella línia esperava **tot
el pintat** (de 120 a 450 ms, i el sostre de tres segons quan el motor anava lent) amb el torn del nucli a dins,
en un pintat que aquest conductor demana **sense esperar**. A més era dins del `now - painted_ms_` del qual el
següent espera aprèn la tinta d'una pàgina, o sigui que el conductor apuntava el seu propi bloqueig com a tinta.
L'amo ho va preguntar amb el log a la mà: *«son necesaris per fer la feina? o es un debug antic que està fent
consultes innecessàries a la eink fent-la més lenta?»*. El que diu el motor es llegeix igualment, on vol dir
alguna cosa: a `wait_paint`. I **`idle()` tampoc no s'hi bloqueja**: ara mira primer el pin (un GPIO, baix vol dir
"encara pinta") i només pregunta el registre quan la línia diu que la tinta s'ha aturat, o quan ja ha passat la
tinta d'una pàgina sense que la línia es mogui.

**I tres segons de sostre volen dir que el pintat gros pot no haver acabat** (0.118.2): una pàgina sencera
en `gc16` mou la tinta dos o tres segons, o sigui que un `flush` que arriba just després en rep un **no**,
amb el motiu del driver (`the previous paint did not finish`, `last_error()`). El que pinta una pàgina
sencera i no té ningú esperant —la **splash** d'un moment del sistema— **espera la tinta i torna a
demanar** (`splash.cpp`, `settle`: pregunta `idle()` cada 20 ms fins a 6 s) i, si tot i així el panell no
l'agafa, el missatge porta el motiu del HAL i no només «el panell no ha pres la imatge». Va sortir a la
placa: `splash boot-alt` dos segons després d'arrencar contestava `the panel did not take the picture`
perquè la neteja sencera de l'arrencada encara s'estava movent (docs/92 §33).

**I una pàgina refusada no es llença** (0.118.2): el camí del `ui.present` es queda amb el dany que el
panell no ha pres (`paint_root` el torna a la llista) i el torna a demanar quan el vidre el pot prendre —
`ui::owes_paint()` ho diu, i el torn del nucli pregunta `ui::idle()` quan hi ha alguna cosa a deure, i
`ui.idle()` de l'app també—. Abans d'això la llista s'esborrava passés el que passés, i una app que fa
**un sol `present` i es queda esperant** es quedava amb la pàgina de l'arrencada al vidre: **l'app s'executa
i no mostra res**, que és el que l'amo va veure a la placa (docs/92 §33).


### La barra del sistema: l'hora, el títol i la càrrega (1/11)

El sistema té una franja pròpia a dalt del vidre (`lib/kernel/bar.cpp`, **en C++ i no en Lua**) amb
l'hora a l'esquerra, el títol de l'app del davant al mig i la càrrega a la dreta, sobre blanc i amb una
línia negra de dos píxels a sota. **48 files**, i la vista d'una app comença a la fila 48: una pàgina que
surt malament no es pot emportar l'hora per davant (docs/30).

**I des de la 0.190.287 n'hi ha una segona a baix, de vint files** (l'amo: *«Afegirem unaltra barra de sistema a baix. Això fará la
vista de les aplicacions una mica mes petita»*): blanca, amb la línia de dos píxels **a sobre** —l'aresta que comparteix amb la
pàgina— i buida de moment. No és decoració: les vint files són del sistema, el dit que hi cau **no és de cap app ni del botó fals de
sota el vidre** (`touch.cpp` decideix el propietari amb la fila on cau el dit, abans de la banda del teclat), i és on anirà el gest
del segon panell lliscant que l'amo té al cap. Es pinta amb la mateixa passada que la de dalt (`paint_ground`), o sigui que no costa
cap pintada més, i desapareix amb ella quan una app demana el vidre sencer. La vista d'una app passa a ser **540 × 892** al Paper
(960 − 48 − 20) i 240 840 B de llenç (docs/30, docs/75, docs/85).

- **Es pinta ella mateixa i només quan canvia alguna cosa seva**: un minut nou, un títol nou, una càrrega
  nova. Cada repàs és un `present` de la seva franja i res més. **Un torn sense novetat és dues
  comparacions i prou**: ni lectura del rellotge, ni de l'ADC, ni pintada. I el que es compara és el que
  es dibuixa: la lectura es fa **una vegada** i els valors viatgen fins al `paint`, perquè llegir-los una
  altra vegada dins del pintat va fer que la barra es repintés cada mig minut sense que res hagués canviat
  (mesurat a la placa l'1/11).
- **La càrrega té una banda morta de dos punts**: el mesurador és un ADC darrere d'un divisor i una
  lectura de 83 torna com a 84 a la següent. La barra ensenya el número però no repinta per un píxel
  d'electricitat, perquè un repintat és tinta i la tinta no és gratis. El rellotge es llegeix com a molt
  cada 2 s i la càrrega cada 30 s.
- **I les icones de la barra són les del projecte del paper, a la seva mida** (0.189.56, l'amo: *«el projecte
  PaperOS te unes icones exquisides a la seva barra del sistema, usb, wifi, bluetooth i l'icona de batería, diría que
  també el de càrrega… Portem aquestes icones a la barra de sistema del lunokOS. La barra de sistema de lunokOS es
  mes baixeta que la de PaperOS, vull usar les mateixes icones, sense escalar per la diferencia d'alçada de la barra»*):
  `lib/kernel/src/bar_icons.cpp` és el port **número per número** de `drawWifiGlyph`, `drawSerialGlyph`,
  `drawBluetoothGlyph`, `drawNtpGlyph`, `drawBatteryGlyph` i `fillBolt` del `PaperOS/src/ui/title_bar.cpp` —el ventall
  del WiFi, la marca de l'USB tombat, la runa del Bluetooth, el rellotge de sorra de l'NTP i la figura de la bateria amb
  el seu llamp—, i **no són un fitxer de píxels sinó un dibuix de línies**: per això es poden portar sense escalar, perquè
  cada un es mesura contra la caixa que rep i la barra els dóna **la caixa del projecte del paper**, 40 × 28 per als
  glifs i 46 × 26 per a la figura. Una barra de 48 files no els toca: el que la barra decideix és **on** van. Les tintes
  mesurades al vidre del projecte del paper (18/10) i comprovades aquí amb un cas de `test_bar` que compta els píxels:
  el ventall **31 × 27**, la marca del port **38 × 21**, la runa **18 × 26**, el rellotge de sorra **19 × 21** i la figura
  **46 × 26**. **I què diu cada icona és un fet del nucli i no una decoració**: el ventall és la ràdio encesa (`net::state()`
  o una feina en curs), la runa és **la ràdio de Bluetooth encesa** —`bt::is_on()`, i no només una provisió per BLE com deia la
  0.189.56 des de la 1.0.12 un teclat, un ratolí o el beacon també l'encenen, i des de la 1.0.16 la clau del panell tanca **tot**
  el que la ràdio pot encendre (teclat, beacon, bateria, consola per BLE i costat amfitrió), o sigui que la marca marxa amb ella—, la marca del port és **el cable** —la placa
  s'està alimentant o una app té el port— i el llamp de la figura és la bateria que s'alimenta. El títol es centra **al tros que li queda** entre l'hora i les icones, que és exactament la regla del projecte
  del paper (`titleRect`).
- **I la mira del cel** (1.0.12, l'amo: *«El GPS mostrarà una icona a la barra de sistema com ho fan wifi, serial, bluetooth...
  Revisa el codi per asegurar-te que les icones es mostren quan toca»*): `bar_icons::kGps` és un dibuix de línies propi —una
  anella de nou píxels de radi, quatre marques fora i el punt del mig, **25 × 25**—, i és la mateixa mira que la icona de l'app
  `gps` (`apps/gps/res/icon.png`) perquè la barra i la pàgina parlin el mateix idioma. Va a la dreta del títol, **després de la
  runa**, o sigui que és la primera que es queda fora en un vidre estret (docs/30, docs/50).
  **I s'encén quan el receptor està en ús i no quan té corrent** (1.0.15, l'amo: *«l'icona de GPS a la barra només quan el GPS
  està en us»*): `gps::in_use()` i no `gps::powered()`. El mòdul pot estar encès sense que el consumeixi ningú —el rellotge del
  cel (`gpssync`) l'encén a l'arrencada i el deixa encès, i un `gps on` a mà també—, i una marca que digui «té corrent» deixa la
  franja amb una mira que no fa res. **La clau del panell és la porta** (1.0.16): amb el tallafoc tancat la marca és fosca encara que
  el rellotge del cel tingui la ràdio encesa. I amb la porta oberta són dues coses les que compten: **les frases NMEA que arriben**
  (l'amo: *«Quan el sistema llegeix nemea per guardar historic SI es mostra (mentre es reben linies, es un ús actiu)»*, o sigui que un
  receptor callat té la marca fosca encara que el commutador digui que sí) i **una pàgina que ha demanat la posició o el cel fa menys
  de cinc segons** (`gps::fix` i `gps::satellites` deixen la marca; cinc segons cobreixen una pàgina que demana cada segon i fan que
  la icona caigui sola mig segon després de tancar-la). Provat a l'emulador de la T5S3: clau oberta i frases arribant → encesa; clau
  oberta i app oberta → encesa; clau tancada amb el rellotge del cel llegint → apagada.
- **I les caixes de les icones són de l'amplada de la seva tinta, no de 40** (0.189.57): the box of the paper project is
  40 × 28 and the drawings are narrower —the fan 31, the port 38, the rune 18, the hourglass 19—, so a box of 40 for a
  drawing of 18 is 22 pixels of air the title cannot use, and with five icons on a strip of 540 that air **is** the title.
  `bar_icons::ink_of()` is what the bar asks, and **an icon that is not lit has no box at all**: the title takes the room
  back. The price is that the title grows when an icon goes out, and that is a whole strip on the turn the signs change
  —a handful of times an hour, when the radio comes on or the cable goes in— and not a jump on every turn, because
  the boxes are still the same while the signs are the same. **I la passada és la que neteja** (1.0.16, l'amo: *«Al desactivar el
  bluetooth desde el panell desplegable l'icona no marxa»*): era un `gld16`, que arriba a prop del nivell i no al nivell, o sigui que
  la icona apagada hi quedava de fantasma gris i el títol deixava mitja lletra al seu lloc vell. Una icona que marxa ha de marxar: la
  franja sencera es renta amb `gl16` —un parpelleig i prou— com quan el vidre de sota ha canviat (docs/50, docs/92).
- **Dues icones més, i són a l'esquerra** (0.189.57, l'amo: *«Afegeix també al costat del rellotge l'alarma en plan
  despertador alarma i el rellotge de sorra per el temportizador»*): the **bell** says an alarm is set —a repeating one, the
  one a person sets for a time of day— and the **hourglass** says something is counting down, which is the clock being set
  from the network **or** a timer somebody left (`alarms::has_once()`). They sit between the hour and the title, so the
  strip reads outwards from the clock.
  **I només s'encenen per a les alarmes que sonen** (0.189.154, l'amo: *«Veig l'icona d'alarma a la barra de sistema, està
  activa per algun motiu?»*): la cua del sistema també porta la feina de fons d'una app —`battery` hi arma una alarma que es
  repeteix cada deu minuts per prendre una mostra, i és `persist`, o sigui que era a la cua a cada arrencada— i la campana
  s'encenia per ella com si una persona hagués posat una alarma. Les dues preguntes de la barra compten ara **només les
  alarmes que han de venir al vidre** (`raise_to_front`): la del rellotge de cada dia i el compte enrere el demanen, la mostra
  de la bateria no, i per tant la franja diu el que una persona ha posat i no el que el sistema s'ha manat a si mateix (docs/60). The alarm is **`U+23F0 ALARM CLOCK`** —a bedroom alarm clock: two bells, the hammer,
  the face, the two handles and the hand— and it is the only icon of this bar that is a **table of bits** and not lines. It is
  a drawing that was tried three times by hand and did not work at twenty pixels: two bells over a face is a smiley, the bells
  glued to the ring are an eyebrow, and a bigger bell with the hammer between the two is an `M`. The table is generated and
  not edited: `python3 tools/make_bar_icon.py` writes `lib/kernel/src/bar_icons_art.h`, it takes the glyph from **Noto Color
  Emoji** at its only size and steps it down to the height asked for, and `ink_of` publishes **18 × 21**, which is the table.
  **Llicència**: la font és SIL OFL 1.1 i el codi de Noto és Apache 2.0 (`https://github.com/googlefonts/noto-emoji`), i
  l'atribució viu al fitxer generat. L'hora de sorra és **19 × 21** i és un dibuix de línies del projecte del paper.
- **I la casella del sistema és l'altre dibuix que ve del clipart** (0.189.90): l'amo la va trobar *«massa bàsica»* quan era un
  quadrat amb una X i la volia **de càpsula** —*«Estic molt segur que al fontawesome trobaràs el que busques»*—, i les dues
  imatges són `U+F204 TOGGLE OFF` i `U+F205 TOGGLE ON` de **Font Awesome 6 Free (Solid)**, rasteritzades a **60 × 40** per
  `python3 tools/make_toggle_mark.py` (que escriu `lib/kernel/src/toggle_mark_art.h`, i tampoc no s'edita a mà). El cos es busca
  i no es demana —el que mana és l'alçada de la tinta—, es dibuixa a quatre vegades la mida i es baixa amb la mitjana de cada
  bloc, que és el que fa els caps rodons rodons. **El gruix el fa la mida i res més**: un pas d'engreixar la tinta després
  de rasteritzar-la tanca el buit entre el botó i el marc i hi deixa fils blancs (vist a l'emulador i descartat per l'amo:
  *«res de bold»*). **Llicència**: les icones de Font Awesome són CC BY 4.0 i la font SIL OFL 1.1, i l'atribució viu al
  fitxer generat i al README.
- **I el candau de `Device Lock`** (0.189.97): la vista el dibuixa amb les primitives del canvas —dues barres i quatre
  discs fan un requadre de cantons rodons, i el disc del sistema fa la resta— i la icona de l'app és **el mateix dibuix a
  una altra mida**, que és el que fa que la cel·la del menú i la pantalla siguin el mateix candau: les proporcions són un
  sol joc de números a `apps/device_lock/device_lock.lua` i a `python3 tools/make_lock_icon.py` (448 × 448, el mateix
  costat que la resta d'icones del menú). Ve de `OLD/PaperOS/src/apps/lock_app.cpp`, on l'amo va haver de demanar dues
  vegades que el candau fos **un dibuix de línia i no una llosa**: el cos és un contorn, la nansa un anell amb les cames
  dins del cos, i la tinta és només la placa del pany, el forat, la ranura i els dos reblons (docs/45).
- **I la casella d'una entrada de menú, que era l'última que quedava feta a mà** (0.189.91): the checkable entry of a menu
  —the View menu of the editor, `read only` and `wrap`— carried a square of two strokes of two pixels and a square of ink
  inside them, drawn by `menu_bar_draw`. A menu row has no room for a capsule, so the same tool writes a second pair,
  `U+F0C8 SQUARE` and `U+F14A CHECK-SQUARE` **del pes Regular** (al Solid el quadre és ple, ■, i no és una casella) a
  **18 × 18**, i el nucli els posa amb el mateix `draw_bits` que la càpsula.
- **I la càrrega es pregunta al `platform` i no a `power::`** (0.189.57): `bar::boot` runs before `power::boot`, which is
  after the shell because it may bring an app back from a sleep, so the first read of the gauge answered nothing and the
  strip said `--` with no figure beside it **for the whole half minute of the read rhythm**. The boot asks the gauge the
  same way for the picture it shows, and the bar does it here (docs/60, docs/85).
- **La qualitat la tria ella, i la regió també** (0.85.2): la franja és **tres caixes de text** —l'hora, el títol
  i la càrrega, cadascuna mesurada amb el text més ample que pot portar— més les tres de les icones i la de la figura, i
  el que canvia és la seva caixa
  i no la franja. Un títol nou és el mig de la barra i no la barra; un minut és el dígit i no el mig. La
  qualitat és **`gld16`, que neteja i no fa cap flaix**: `du` pinta però no neteja —i el dígit d'abans es
  queda al vidre—, `gc16` neteja a canvi de dos ensurts i `a2` deixa dos setzens del que hi havia. És la
  regla que el projecte ja tenia escrita: res que parpellegi no arriba al vidre, i netejar és `gld16`
  (docs/92). **I la franja sencera també va a `gld16` des de la 0.179.40**: el boot, una tornada de pàgina i
  una imatge que hagi rentat el vidre són una franja sencera, i `gc16` allà eren dos flaixos de tota la franja
  cada cop; la franja és **de dos nivells** (paper 15, línia i lletres 0, `font::draw` baixa un sol nivell), o sigui
  que el rentat que deixa dos setzens aterra **al** nivell i no a prop —el que queda de la pàgina de sota és un
  tretze i no una banda negra—, i un cas de la suite comprova que no hi ha cap píxel de la franja que no sigui zero
  o quinze (`test_the_strip_of_the_bar_is_two_tones`, docs/50).
- **I el dit que hi cau és del sistema** (0.179.22): arrossegar-lo cap avall obre el **panell del sistema**, una
  targeta blanca penjada de la franja —d'un terç de la pàgina fins a la 0.192.24, i de les files que les seves claus necessiten des
  d'aleshores (0.192.25)—, i la pàgina de sota queda retinguda mentre hi és. **El botó de la cantonada dreta tanca l'app del
  davant** (0.179.23) i ho fa pel camí únic de sortir d'una pàgina —i **no es dibuixa sobre un llançador** (0.179.25), que
  és la pàgina que no es deixa—, i **el de l'esquerra, una fletxa, torna l'app a la vista de sota** (0.179.52) pel mateix
  camí que el pessic de gran a petit, i tampoc no es dibuixa quan l'app no té cap vista a sobre de la primera. Les maneres de tancar la targeta són totes de la persona: un toc fora seu i un
  lliscament cap amunt que hi comenci (0.179.49). El gest, el llindar, la rodona i què hi sent
  l'app són a docs/30, «El panell del sistema».
- **I la franja de baix té la seva pròpia targeta** (0.192.23, l'amo: *«Vull un panell desplegable a la barra inferior que es desplegui
  igual que el superior però a l'inversa»*): `panel_low` és el bessó de la de dalt —neix de la franja de baix, **puja** amb un arròs de
  seixanta píxels, i se'n va amb quaranta cap avall que comencin fora d'ella o amb un toc fora—. **El gest que en tanca una no obre
  l'altra**: `kernel::poll` crida la de baix **abans** que la de dalt i cada targeta que és fora es queda el gest que la tanca, o sigui
  que amb la de dalt a sobre un arròs cap amunt des de la franja la tanca i no obre la de baix, i amb la de baix a sobre un arròs cap
  avall des de la barra la tanca i no obre la de dalt (docs/30). **I el contacte que una targeta s'ha quedat és seu i prou** (0.192.24):
  un arròs lent és un `long` i un `drag` del mateix dit, i el `drag` que ve després del `long` que ha tancat una targeta no obre l'altra
  (`touch::forget_gestures` gasta el contacte, docs/85).
- **I la fila de Settings és a baix de tot** (0.192.24, l'amo: *«Tots els botons de fila de Settings han d'anar abaix: Settings, Home,
  Close i Back al panell de sistema inferior»*): les quatre que naveguen —la roda, la casa, la creu i la fletxa— les pinta `panel_low`
  a frec de la franja de baix, en l'ordre de sempre (`Settings`, `Home`, `Close`, `Back`), i la targeta de dalt es queda les set que
  paren la placa i encenen les ràdios (`Poweroff`, `Sleep`, `Reboot`, `Lock` i `Bluetooth`, `WiFi`, `GPS`), amb la fila de les ràdios
  penjada del mànec perquè no quedi una banda de paper buit sota d'ella. **I les tres són tallafocs i no commutadors** (1.0.16,
  l'amo: *«Aquests botons son tallafocs, si aquests no estàn ON, cap app pot usar els serveis»*): amb una clau tancada no n'hi ha prou
  que el servei estigui aturat — **cap app el pot obrir per sota**: el Bluetooth tanca el teclat, el beacon, el servei de la bateria,
  la consola per BLE i el costat amfitrió (`bt::stop`), i totes les portes de `bt::` contesten que no; el GPS tanca `gps.info()` i
  `gps.sky()`; i el Wi-Fi refusa qualsevol feina amb `E_NORADIO` —ni una cerca, ni una baixada, ni l'hora— i no aixeca la ràdio ni a mà.
  **I girar-les és de la persona i d'una app d'administrador** (1.0.18, l'amo: *«els botons del panell desplegable Wifi, Bluetooth i GPS
  son killswitch. Les apps admin poden també activar i desactivar el killswitch. Les apps sense admin només poden consultar si tenen
  permis i si fan cap petició el sistema els deixa o no segons l'estat del killswitch»*): les cinc portes de Lua que giren una clau
  —`cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` i `gps.off()`— contesten **`E_PERM`** a una pàgina que no té `admin` al
  manifest, i només la llegeixen; les pàgines que sí que la giren són les tres del servei (`bluetooth`, `wifi`, `gps`) i `settings`,
  que són d'administrador. El que fa una altra pàgina és **demanar el servei** i el sistema li'n dona o no segons la clau: `btkbd` i
  `bthid`, que abans encenien el Bluetooth tot sols per poder-hi escriure, avui diuen que la clau és tancada i prou. La icona de la
  franja només s'encén quan el servei està obert **i** està treballant (vegeu la mira del GPS i la runa, a sota), o sigui que una clau
  apagada no deixa cap marca encesa (docs/30, docs/40, docs/50). **I una pàgina que demana el servei diu quina clau falta** (1.0.19):
  el refús del wifi té nom propi —`E_NORADIO`— justament perquè la pàgina pugui dir «obre el Wi-Fi» i no «la ràdio no respon», i les
  que el demanen ja el tradueixen: el mapa, el temps, el Jellyfin, la botiga, el rellotge, la pàgina del Wi-Fi i el sync de Settings
  diuen *the Wi-Fi key of the panel is off* en comptes del codi (docs/30).
  **La tercera de les ràdios és el GPS** (1.0.13, l'amo: *«Treu la
  funcionalitat de "Mesh", treu la icona del Mesh al panell desplegable i posa el GPS»*): la mira de `crosshairs` de Font Awesome
  (`data/res/icons/gps.png`), amb la paraula `GPS` a sota, i el que encén és **el mateix commutador desat que el botó de l'app i que
  `cfg gps on|off`** (`cfg::set_gps_on`), o sigui que la clau mana el receptor del cel i la icona de la barra (`bar_icons::kGps`) diu
  què fa. **El cercle diu l'estat**, com a les altres dues: buit apagat, ple amb la marca en paper encès. **El que saben no s'ha mogut**: `a_page_key_is_there`
  i `press_a_page_key` són de `panel` —el portal diu quines apps hi ha, el shell diu quina pàgina es pot deixar i quantes vistes té— i la
  targeta de baix només les pinta i les toca, o sigui que no hi ha dues idees de la mateixa clau (docs/30, docs/45).
- **I les dues targetes fan les files que necessiten** (0.192.25, l'amo: *«Ara els panells son molt grans per el contingut que tenen, no?»*):
  el mànec, la seva línia, l'aire i les claus, i res més —**cent cinquanta-sis files** la de baix i **dues-centes quaranta** la de dalt, contra
  el terç del vidre (tres-centes quatre) que era la seva forma des de la 0.179.22 i que era la mida d'una targeta de tres files—. El terç
  només hi torna com a sostre d'un vidre més baix que les seves claus (docs/30, docs/92).
- **I una app d'administrador pot treure la barra i deixar-la fora** (0.189.99): `admin.LockScreen(true)` és el vidre
  sencer de la 0.136.0 amb el pany posat, i el que tanca és **aquesta targeta**: el gest que l'obre comença **a la
  franja**, o sigui que sense franja no hi ha targeta, i sense targeta no hi ha la creu que tanca l'app del davant ni la
  fletxa que torna a la vista de sota. És el que necessita una pantalla de bloqueig —`apps/device_lock`, que és l'única
  app amb el permís `admin` avui—: una porta que es deixa obrir amb un gest del sistema no és una porta. **El pany no és una
  manera de tancar el sistema**: la tecla de la placa i el final de l'app el tornen a obrir, perquè una placa que es
  quedés sense franja i sense pàgina no la pot fer servir ningú (docs/30, docs/40).
- **I els tres tocs que tanquen l'app també es poden cedir** (0.189.101): el sistema pren el `triple` de la cua abans que la
  pàgina el llegeixi —és la sortida de tota app, i una pàgina no l'ha de poder amagar— i `admin.triple_tap_close(false)` el
  deixa a la cua per a una app que el necessita, que és el que fa una pantalla de bloqueig que compta els tocs per obrir-se.
  La cua els torna a prendre quan l'app s'acaba, i les tres premudes de la tecla del mig no es toquen: són l'altra carretera i
  la vàlvula d'una pàgina que no respon. **I un `ui.button` sense vores sobre una pàgina no té buffer** (0.189.101): la seva
  cara es pinta al canvas del pare, i el `draw_clear` dels cantons esborrava tota la pàgina; ara la cara és la caixa del botó
  (trobat amb el candau del `Device Lock`, docs/30).
- **I quan el vidre queda net sota seu, s'ha de dir** (0.164.3): una imatge de l'arrencada de l'app
  (`splash::show`) renta **tot** el vidre —la franja amb ell— i la barra, que només es pinta quan canvia
  alguna cosa seva, després no sabia que l'hora i la càrrega havien desaparegut: el títol nou repintava la
  **caixa del títol** i prou. Per això el sistema demana un `bar::refresh()` (una pintada sencera de la
  franja, `gc16`) **just després d'una imatge que ha rentat el vidre** —la de l'app a `run_app` i la que
  algú demana amb l'ordre `splash`— i **en tornar de la pantalla sencera** (`ui::make_view`). **Els moments
  que baixen la placa no el demanen**: el `poweroff`, el `reboot` i la son pinten la seva imatge i la barra
  no ha de tornar-hi fins a la propera arrencada.
- **Un splash no és una imatge de programa de dibuix: és el pla del vidre** (0.179.15). Un `.bmp` de 540 per
  960 amb vuit bits és **519 478 B** i el panell en té quatre, o sigui que el camí antic llegia el fitxer
  sencer, convertia 518 400 píxels amb una lluminància i un llindar del dither **un a un**, escrivia una
  segona memòria de 246 240 B i la blitejava. El que la placa llegeix ara és un **`.e4`**: quatre bits a
  píxel, un byte per a dos, el de l'esquerra al nibble alt, `width/2` bytes per fila i **cap capçalera** —
  exactament l'embalatge de la imatge del controlador—, que són **259 200 B** del vidre de 540 per 960 (la
  franja del sistema inclosa, que es pinta a sobre després).
  Es llegeix en un sol bloc i es bliteja a `0,0` amb un `memcpy` per fila: ni descodificació, ni segona
  memòria, ni el rentat previ (el blit cobreix cada píxel). L'ordre d'extensions fa que **`e4` guanyi** sobre
  el PNG, el BMP i el JPEG d'aquell moment, i un pla que no és la mida d'aquest vidre es refusa amb la raó
  («the plane is not the size of this glass») en comptes de pintar-se en una cantonada.
  **`tools/e4pack.py`** és qui el fa, i la seva aritmètica és la del descodificador i no una segona: la
  lluminància 601 (`(77r + 150g + 29b + 128) >> 8`) i el dither ordenat de quatre per quatre
  (`(grey * 15 + bayer[y & 3][x & 3] * 16) / 255`), o sigui que una imatge empaquetada és la que el sistema
  hauria pintat, píxel a píxel. **`make_disk` la fa servir a cada build** d'una placa amb vidre i deixa el
  `.bmp` fora de la imatge: les tres imatges de l'arrencada passen de 1 558 434 B a 777 600 B, i el que
  arriba al controlador per a cada una baixa de 519 478 B llegits i descodificats a 259 200 B copiats.
- **I una imatge que no és un pla es retalla a la seva tinta i el fons de la pàgina el diu el seu marge** (0.179.39):
  el camí del PNG/BMP descodifica el fitxer, mesura **l'anella exterior** de la imatge —si més de la meitat dels seus
  píxels són foscos, la pàgina és tinta (0), i si no paper (15); un empat és paper— i **descarta l'aire uniforme** al
  voltant del dibuix (un píxel és dibuix quan és a més de dos nivells del fons, que és el que deixa el dither d'una
  àrea plana), o sigui que el que es bliteja i el que el panell mou és **el dibuix i prou**, centrat. La columna on
  comença es fa **parell**, perquè el nibble de l'esquerra d'un byte és el píxel del costat. El segell de la versió es
  pinta amb el nivell **contrari** al de la pàgina (tinta sobre paper, paper sobre tinta), i la línia del registre diu
  el dibuix i la pàgina: `SPLASH /apps/x/res/splash.png, 302x448 at 119,256, a drawing of 420x520, the page is paper`
  (docs/30, docs/40).
- **I la imatge s'ha d'acabar de moure abans que la placa se'n vagi** (0.165.1): `splash::show` espera la tinta
  que es movia **abans** de la seva imatge i després demana un `gc16` de tot el panell, que és mig segon de
  tinta. Un `reboot` que talla la placa on la crida l'ha trobada deixa el vidre amb la pàgina d'abans: el que
  va veure l'amo era la imatge «massa tard, i no es veu». `splash::wait()` dona un torn al panell —el
  conductor pren l'ordre de la pintada al torn següent— i després espera `idle()` amb el sostre que el splash
  ja tenia, perquè un panell que no contesta no ha de retenir una placa. El demanen els **tres moments que
  baixen la placa**: `reboot`, `poweroff` i el son profund (docs/50).
- **El text és una font de 5 × 7 píxels** (`lib/kernel/font.cpp`), escalada al doble i dibuixada amb un
  rectangle per tirada horitzontal i no un per píxel: 295 bytes de taula i cap decodificador. **Només
  majúscules**: una minúscula es dibuixa com la seva majúscula, que és el que feia una barra de títol
  durant dècades (docs/30).
- **L'hora és la del rellotge, en UTC**, perquè el sistema té una època i cap zona: una zona és un ajust,
  i el dia que n'hi hagi serà una línia d'aquí i no una endevinalla (docs/60).
- **La càrrega es llegeix com a molt cada 30 s i l'hora cada 2 s** —una lectura és l'ADC i no un
  registre— i sense indicador de bateria la barra diu `--` (docs/50).


### Una sola orientació per al vidre, per a la pàgina i per als dits (1/11, mesurat)

El xip del tàctil compta en un marc propi —la seva configuració diu **540 × 960**— i la pàgina on dibuixa
una app també és **540 × 960** (vertical), perquè el gir del vidre es fa tot en software. **Els dos marcs
són el mateix, i del dret**: quatre tocs, un a cada cantonada de la pàgina, i el que el xip va dir (placa,
1/11, docs/95 E-6)

| Toc | `raw` del xip | Pàgina |
|---|---|---|
| dalt a l'esquerra (el rellotge) | `46,28` | `46,0` |
| dalt a la dreta | `515,49` | `515,21` |
| baix a l'esquerra | `31,926` | `31,898` |
| baix a la dreta | `500,920` | `500,892` |

La `x` creix cap a la dreta i la `y` cap avall, igual que es pinta la pàgina: **ni quart de volta ni
mirall**. El `touch.caps()` anterior donava el marc del xip i el `ui.caps()` el del vidre, i una app que
pintava un botó i comprovava si l'han tocat havia de girar els números ella mateixa; ara no.

| Qui | Què dona |
|---|---|
| `display.rotation()` | 0, 90, 180 o 270: quant està girat el contingut del vidre respecte del marc del xip (270 de fàbrica) |
| `touch.caps()` | **la mida de la vista de l'app** (540 × 892 amb les 48 files de dalt i les 20 de baix), que és on es dibuixa |
| `touch.read()` i `touch.gesture()` | coordenades **de la vista de l'app**, no del xip |

La conversió es fa **una sola vegada**, a `turn_frame()` de `lib/kernel/src/touch.cpp`, just quan el marc
es llegeix del xip (`kernel/orientation.h`, que és aritmètica pura i té prova pròpia al PC) i després es
desplaça al lloc de la vista. Com que a **270** el marc del xip i el de la pàgina coincideixen, el gir és
**zero** amb la pàgina de fàbrica (`kChipPage = 270`): girar la pàgina 180 graus gira el dit 180 graus, i
prou.

**Cap punt es descarta.** La primera versió llencava els punts que no queien dins del marc que esperava, i
el resultat va ser **un tàctil que no contestava gens** (placa, 1/11): un filtre que, quan s'equivoqui,
deixa l'app sense toc és pitjor que no filtrar. Un dit que cau a la barra és de la barra, però es queda
—es filtra a la vora de la vista—.

Per mesurar-ho hi va haver, durant la 0.18.0 i la 0.18.1, una línia de consola amb el primer marc de cada
toc (`touch: raw 46,28 (chip 540x960) -> page 46,0 (view 540x932)`). **Ja no hi és** (0.18.2): les quatre
cantonades estan apuntades aquí i la prova del PC en guarda els quatre números, i una consola que escup una
línia per toc no és una consola d'un sistema que es pugui fer servir. Si algun dia es canvia de panell o
sospita un mirall, es torna a posar allà mateix: és una línia.


### La imatge d'un moment: la splash (0.111.0)

**Hi ha una sola cosa del sistema que pinti el panell fora d'una pàgina**, i és la imatge d'un moment: a
l'arrencada, quan la placa marxa, quan està al cable. Es fa així perquè són justament els moments en què no hi ha
cap app al davant —una placa que s'aixeca encara no té ni prompt, i una que baixa acaba de tancar la seva app—.

- **La neteja és de tot el panell**: `clear(15)` i un sol `flush(gc16)`, que és el mode que s'emporta el fantasma del
  que hi havia i no només el rectangle de la imatge. Una imatge centrada sobre un tros de la pàgina de abans és una
  imatge amb un fantasma a sota.
- **La imatge va al mig i no s'escala mai**: una imatge més gran que el vidre es talla pel seu centre i una que hi
  cap es deixa tal com és. Escalar quatre bits és un blur, i el que fa la splash és ensenyar el que hi ha al fitxer.
- **I el fitxer és el dibuix, no la pàgina** (0.183.4, l'amo: *«per què l'splash charging i lowbatt són a pantalla
  completa? són blancs de fons!»*): el que es pinta ja era el dibuix —`splash::show` treu la vora uniforme de la imatge
  (`drawing_of`) i el centra—, però el paper que el volta s'escrivia al disc, es llegia sencer, es descodificava i es
  llençava: 540 × 960 de blanc per a una insígnia de 456 files. Les sis imatges dels moments es retallen **a la caixa de
  tinta** (regla del sistema: un píxel a més de dos nivells del paper és dibuix) i el vidre no canvia ni un píxel, perquè
  el que es pintava era el dibuix i segueix centrat. **Els dibuixos del boot no es toquen**: són pàgines del vidre
  sencer i la pàgina és el dibuix.
- **Els moments són paraules**, i la paraula és el nom del fitxer: `/res/splash/<moment>.png` (o `.bmp`, `.jpg`) i,
  si el moment no en té, `/res/splash.png` per a tots. Un moment sense imatge **no pinta res i diu per què**: una
  splash que dibuixa una endevinalla és una placa que amaga un fitxer trencat. Des de la 0.114.0 són les paraules de
  la comanda, i des de la 0.183.0 són **set**: `boot`, `poweroff`, `reboot`, `charging`, `sleep`, `lowbatt` i `oops` —
  el mateix joc que accepta la comanda i que un manifest pot nomenar amb `splash` (docs/40). **`boot-alt` ja no hi és**
  (l'amo, 11/11: *«boot-alt.png i boot.png no han d'estar a la llista del boot»*): el boot no és un dibuix sinó **els
  dibuixos que el disc porta**, i un segon mot per a un segon logotip era un commutador del pintat que les imatges ja fan.
- **I el boot en té més d'un** (0.178.5): un moment pot portar diverses imatges amb el mot i una cua —`boot-2.bmp`,
  `boot-3.bmp`, `boot-5.bmp`—, i **una d'elles es tria amb `ISystem::random()` a cada engegada**, o sigui que la
  mateixa placa no diu el mateix dues vegades (i un `--seed` de l'emulador sí, que és el que fa repetible una prova).
  Una cua que sigui **el mot d'un altre moment** no és un dibuix d'aquest —`boot-alt.png` era el d'un moment i no ho
  és—, i un nom que no és d'una imatge que aquest sistema llegeixi no entra al sorteig. `splash` i `cfg boot`
  ensenyen **la imatge que es dibuixaria**, i no el nom pla del moment, perquè una llista que digués `boot.png` mentre
  el boot dibuixa `boot-3.bmp` seria una llista que menteix.
- **La del son és un dibuix i no una paraula** (0.189.55, l'amo: *«vull canviar l'splash del estat Sleep per una imatge
  adorable d'un os bru dormilega… la vull de fons transparent»*): `sleep.png` és un os que dorm, i **el "fons transparent"
  d'una tinta electrònica és el paper**: el panell no té alfa, i el que el sistema fa amb una imatge és rentar el vidre
  amb el color de la **vora** de la imatge (`splash::background_of`) i pintar-hi el dibuix al mig. L'arxiu que va arribar
  era un WebP **sense canal alfa i amb el tauler de quadres blanc i gris dibuixat als píxels** —la falsa transparència
  d'una previsualització—, o sigui que `tools/make_bear_sleep.py` treu el tauler amb un **flood fill des d'una cantonada**
  i una tolerància de seixanta (els dos grisos del tauler són 255 i 239, quaranta-vuit de distància sumant les bandes, i el
  marró és a dos-cents), es menja **un píxel de l'aire de la vora** —el dibuix estava antialiasat contra els quadres grisos
  i aquesta vora es llegiria com una franja grisa sobre paper blanc—, retalla el dibuix, hi deixa **vint-i-quatre píxels de
  paper** al voltant (el que fa que la vora que `background_of` llegeix sigui paper i la pàgina surti blanca) i el deixa a
  **500 × 310**, que és el que es veu al vidre. **La línia `by cleanpng.com` que portava el fitxer a sota de l'herba no hi
  és**: no és el dibuix, i el dibuix és el que es pinta. La font es queda a `tools/splash-sources/` com les altres.
- **I el lector de PNG va haver d'aprendre a ajuntar els trossos del stream** (0.189.55): a 79 KB, aquesta és la primera
  imatge de l'arbre que un programa de dibuix escriu en **més d'un `IDAT`** (un cada 65 536 bytes de stream), i el lector
  la refusava —`the file is not a picture this system reads`— perquè la comparació que havia de dir «aquests dos `IDAT` van
  seguits» demanava que els dos cossos es toquessin, i entre dos cossos hi ha **dotze bytes** (el CRC del davant, la mida
  d'aquest i el seu tipus). Ara els ajunta, i com que el zlib d'aquest projecte és d'una sola crida, els cossos es copien
  al bloc del cridador quan són més d'un (docs/30, docs/75).
- **El que hi ha al disc, el 15/11**: **sis PNG, tots a la mida del seu dibuix** (0.183.4) —`poweroff.png`
  **306 × 118** (3 383 B), `reboot.png` **249 × 123** (2 343 B), `sleep.png` **500 × 310** (79 032 B, l'os que dorm), `oops.png`
  **257 × 113** (2 632 B), `charging.png` **293 × 200** (2 317 B) i `lowbatt.png` **540 × 456** (9 719 B); abans eren
  quatre de 460 × 200 i dues pàgines de 540 × 960—, i els **tres dibuixos del boot**, `boot-2.bmp`, `boot-3.bmp` i
  `boot-5.bmp`, de **540 × 960** i vuit bits (519 478 B cada un), que són tres pàgines d'un wireframe i omplen el vidre
  sencer. **`lowbatt.png` no pot ser més estreta**: la línia `The battery is running out.` fa 548 px a la seva cara de
  36 i la pàgina del projecte vell en té 540, o sigui que la còpia la talla a les dues vores —així la dibuixava el
  PaperOS i així es va copiar— i el mínim d'aquell dibuix és l'amplada del vidre. **Les dues imatges del logotip ja no hi són**
  (0.178.5): `boot.png` era **una fotografia de la Lluna** (`as11-44-6667`, la lluna plena fotografiada des de l'Apollo
  11, obra del govern dels Estats Units i per tant de domini públic) amb el cel tret, i `boot-alt.png` era la mateixa
  lluna **en clipart**; totes dues viuen a la història del projecte (`git show 9dfa038:data/res/splash/boot.png`) i
  `tools/make_splash_images.py` ja no les escriu. **Cap moment del disc queda sense imatge** des de la 0.183.0 (`sleep`
  no en tenia i era el cas que una prova feia servir per comprovar que un moment sense imatge ho diu); aquest camí el
  prova `splash::show` amb un camí que no hi és.
- **Les dues pàgines són del projecte vell, copiades** (0.183.1, l'amo: *«per l'splash de batería agafa el del projecte
  antic PaperOS… fes una còpia exacta»* i *«fes el mateix amb charging»*): `lowbatt.png` és
  `drawPowerOffScreen(canvas, PowerOffNotice::BatteryLow)` del `PaperOS/src/ui/power_screen.cpp` —la insígnia de
  `drawBatteryLowMark`: la pila de quatre cel·les amb la de baix plena i el triangle d'avis amb la vora de paper i
  l'admiració— amb el tema d'aquell projecte (`padLarge` **18**, `gap` **10**) i les seves tres cares
  (`font_ui48b`/`ui36b`/`ui28b`, que són DejaVuSans-Bold a 48, 36 i 28 px amb 57/45, 43/34 i 33/26 d'alçada i ascens); i
  `charging.png` és `ChargingApp::arrange` i `::onDraw` del `PaperOS/src/apps/charging_app.cpp` —el cos de 40 % del
  costat curt, la paret del 7 %, el terminal del 10 % i el llamp de sis punts de `title_bar.cpp` (`fillBolt`)—.
  `tools/make_splash_from_paperos.py` és el port número per número, i **la imatge font que hi havia es queda a
  `tools/splash-sources/`** (la captura del PaperOS per a la de la pila; de la targeta de càrrega no n'hi ha cap, perquè
  el seu `ui_preview.cpp` no la dibuixa, i la font és el codi). La còpia es va comprovar contra la captura: la caixa de
  tinta és la mateixa (**251..707**) i la insígnia difereix en **67 píxels sobre 11 468** de tinta, que és l'antialiasing
  de la vora del triangle. **L'única cosa que no és una còpia és el nom del sistema**: la primera línia diu `lunokOS` i
  no `PaperOS`, perquè aquesta placa no és l'altra.

Des de la consola: **`splash`** (la llista de moments i la imatge que hi ha),
**`splash boot|poweroff|reboot|charging|sleep|lowbatt|oops`** (la del moment), **`splash /ruta/al/fitxer.png`** (una imatge
qualsevol) i **`splash hide`** (el vidre torna a paper). Des d'una app són les mateixes dues coses amb dos noms:
**`ui.splashes()`** (les paraules que aquest build té, en l'ordre del sistema) i **`ui.splash(word)`** (la imatge), i l'app
`splash` del disc és la pàgina que les ensenya totes (docs/30).
L'ordre en què s'encenen és el del sistema, i **el de l'arrencada és el primer moment possible** (0.115.0): a
`kernel::boot`, just després dels muntatges i dels ajustos (el dibuix és un fitxer i és el que la persona ha
triat) i **abans de la resta del maquinari** —les alarmes que han sobreviscut al tall, la ràdio, els sensors, la
barra—, o sigui que tot això es fa mentre el vidre ja diu lunokOS. És la mateixa crida que fa la comanda
`splash boot`, i una placa sense pantalla contesta `no glass` i segueix, que és l'únic lloc on pot dir-ho. **Quin
dels dibuixos surt no el tria ningú**: es tria sol, a cada engegada (0.178.5), i el que la persona pot triar és el
mot —`cfg boot boot`, l'únic que hi ha— que és el que queda desat a l'NVS (`cfg/boot`) i el que fa que un `splash`
digui **quin dibuix sortiria ara** (docs/30, docs/70).

**Els moments i el que els encén, des de la 0.183.0** (`power::boot_picture` i `power::going_down_picture`, que és on
viu la regla sencera):

| moment | quan | quin mot surt |
|---|---|---|
| `boot` | a `kernel::boot`, abans del maquinari | el dibuix de `cfg boot`, o **`lowbatt`** si la pila és sota el llindar i no hi ha cable |
| `sleep` | a `power::sleep`, abans que el xip pari els rellotges i **només en un son profund** (un de lleuger és una becaina i no pinta res) | `sleep`, o `lowbatt` si la pila és el motiu |
| `poweroff` | al comandament `poweroff`, abans que el rail baixi | `poweroff`, o `lowbatt` si la pila és el motiu |
| `reboot` | al comandament `reboot`, abans de reiniciar | `reboot` |
| `charging` | el moment del cable, que cap camí no encén sol encara | `charging` |
| `lowbatt` | a l'arrencada i a la baixada, quan la pila és sota el llindar | `lowbatt` |
| `oops` | quan el sistema no pot presentar la seva pròpia pàgina —l'app de casa no arrenca a l'arrencada— i el prompt és l'única porta que queda | `oops` |

- **El llindar és un número i una funció** (`power::kLowBatteryPercent`, **cinc per cent**): una pila que es llegeix, un
  cable que no hi és i una càrrega en el llindar o per sota. Una placa que no llegeix la pila no diu mai «buida», i una
  placa al cable no diu mai que s'ha acabat (docs/50).
- **Un pànic no es pot pintar**: el xip que pànica no està conduint el vidre, i un `gc16` des del gestor de pànic és una
  pàgina que no arriba. Per això `oops` és la cara d'un sistema que **ha decidit** que no pot seguir i no la d'un abort.
- **Una app que posa una imatge i torna** (`ui.splash`) deixa la barra del sistema deuda: la imatge renta el panell sencer
  i la franja de l'hora amb ell, i és la pàgina que torna la que la torna a pintar (`present_for_lua`, `bar::refresh`), no
  el moment de la imatge —una barra pintada mentre la imatge és al vidre és una franja del sistema sobre un dibuix.
**Una imatge d'una app** que la nomeni al seu manifest (`"splash": "res/logo.png"`) es pinta de la mateixa manera
just abans que arrenqui l'intèrpret, i la primera pàgina que l'app presenta se l'emporta (docs/30, docs/40).

### La pàgina es gira en software, i és vertical per defecte (1/11)

El panell viu en **960 × 540** (el marc del controlador) i **una app dibuixa en una pàgina de 540 × 960**:
vertical. El gir es fa **tot en software**, a dins del driver, i el controlador només veu el seu marc.

- **La imatge es guarda en el marc de la pàgina** (`It8951::image_`, 540 × 960), així que compondre-hi és
  una còpia i no una transformació.
- **El gir es paga només pel que s'envia**: a `flush`, cada fila del vidre es **recull** de la imatge
  (`gather_row`) girant píxel a píxel, i la comanda `LD_IMG_AREA`/`DPY_AREA` porta el rectangle ja en el
  marc del vidre (`logical_to_native`). Una pàgina sencera són 518 400 píxels; un quadrat de 40 × 40, 1 600.
- **Hi ha una sola crida i un sol valor**: `ui.rotation([degrees])` des de Lua, `ui::set_rotation` i
  `display::rotation()` al nucli. Tornar-la fa tres coses alhora: el driver torna a fer la imatge amb els
  costats canviats, el sistema torna a fer la pàgina de l'app (`on_resize` l'hi diu) i la barra es repinta
  sencera a dalt de la pàgina nova.
- **Els dits també giren**: `touch` fa el gir invers de la pàgina respecte de **270**, que és el gir en
  què el marc del xip i el de la pàgina són el mateix (docs/50, «Una sola orientació…»).

El número que el gir no pot inventar és **a quin gir el marc del xip i el de la pàgina coincideixen**
(`kChipPage` a `touch.cpp`): està mesurat a **270** tocant les quatre cantonades (docs/95, E-6). Els altres
tres girs en surten, i no queda cap número per endevinar.


### Què en fa el sistema, avui (1/11)

| Peça | Estat | Què falta |
|---|---|---|
| ESP32-D0WDQ6-V3, 240 MHz, 520 KB de SRAM | **fet**: consola, disc, NVS, xarxa, son | — |
| 16 MB de flash | **fet**: 2 108 973 B (50,3 %, mesurat amb la 0.13.0 l'1/11) i 11,9 MB de disc | — |
| **8 MB de PSRAM** (4 MB mapejats) | **fet de codi i mesurat a la placa** (31/10): `extra_memory()` a la plataforma torna els tres números (xip, adreçable, lliure) i `pal::IExtraMemory` assigna a la PSRAM; l'intèrpret hi posa els blocs de 4 KB en amunt i el sostre de les apps és la PSRAM **mapejada** (4 096 KB). `mem` diu `extra memory 4067 of 4095 KB usable, of 8192 KB on the chip (psram)` i `sys.heap()` en dona els bytes. Els altres 4 MB són al **`himem`** (`mem` en diu el lliure, el total i la finestra, i `mem himem` n'escriu i en rellegeix 32 KB, 0.190.173) i **no són transparents**: mouen els blocs sota el punter, i per això **hi viuen les cachés de sessió de 32 KB en amunt** (`read_at`/`write_at`, una regió alhora, 0.190.174) i el que hi ha a la PSRAM són les cares, les fonts i les imatges (docs/75, docs/90) | comprovar que una app d'1 MB hi cap (docs/95, E-4) |
| **Panell e-ink ED047TC1/ET047TC1 + IT8951E** (SPI 15/14/12/13, BUSY 27, alimentació GPIO23) | **fet de codi i amb crida de Lua** (1/11): `ISurface` al HAL (una superfície de 4 bits amb el rectangle brut i un `flush` que no espera), el driver a `esp32/it8951.h` (trames de 16 bits, `GetDeviceInfo`, el bus de la targeta a **10 MHz** —la del fabricant— fins que el handshake es vegi al vidre, amb un sostre de 26,7 MHz per la matriu de GPIO, mesurat l'1/11—, els vuit modes) i, des de la 0.14.0, res de Lua que arribi al vidre directament: una app dibuixa a la seva vista (`ui.*`) i `ui.present` és el que compon. La capacitat **s'anuncia** quan el controlador contesta. **El sistema només pinta la barra**, les 48 files de dalt; la pàgina és sempre d'una app | **fet** (1/11, 0.13.0): la imatge arriba i surt recta; falten el sentit dels nivells i el temps d'un `gc16` (docs/95, E-7) i la política d'encesa de GPIO23. El **text** ja hi és per a la barra (una font de 5 × 7, 0.16.0) i no pas per a una app |
| **GT911**, tàctil de dos dits amb gestos (I2C 0x14 o 0x5D, INT GPIO36) | **fet de codi i amb crida de Lua** (1/11): `ITouch` al HAL, el driver a `esp32/gt911.h` (les dues adreces, la configuració de 186 bytes, el marc de cinc punts i el zero que el tanca), `touch.caps`/`read`/`gesture` a Lua i una app que llegeixi el panell; el sistema en fa `tap`, `double`, `triple`, `long`, `drag` (amb un dit o dos), `two` i `pinch`. La capacitat **s'anuncia** quan el xip contesta (vegeu «El tàctil», a sota) | la **velocitat de mostra** (contar frames amb el dit, docs/95 E-6) i la política d'energia del pas 8; el marc ja està mesurat amb quatre tocs, un a cada cantonada (1/11) |
| **SHT30** (I2C 0x44) | **fet i provat al xip** (1/11): `ISensor` al HAL (`read(celsius, humidity)`), el driver a `esp32/sht30.h` —la comanda, els dos CRCs i les dues fórmules del full de dades— i `env.read()` des de Lua. La capacitat s'anuncia **només si una mesura sencera arriba amb els dos CRCs bons**. El primer enviament a la placa (1/11, 0.10.0) va dir `env no` amb `i2c: read of 44 failed (ESP_ERR_TIMEOUT)`: **el bus només deixava 100 µs de clock stretching** i el xip n'aguanta sis mil·lisegons (vegeu «El bus ha de deixar…», a sota); amb la 0.10.1 la placa diu **`env yes`** i `env.read()` dona `21.1 C 63.5 %` (docs/95, E-5) | que la temperatura **quadri amb un termòmetre** de la mateixa sala (docs/95, E-5) |
| **FM24C02**, 256 B (I2C 0x50) | **fet** (31/10): `esp32/fm24c02.h`, un `IStorage` que **és el xip** —llegeix i escriu per la I2C, sense còpia a RAM— muntat a `/fram`, i l'emulador el té com a `fram.bin` (`Model::fram`) | provar-ho al xip: que contesti a 0x50 i que els bytes hi siguin amb la bateria treta (docs/95) |
| **BM8563** amb pila (I2C 0x51) i la seva alarma al SY7088 | **fet**: l'hora, el despert, i `poweroff` | les dues proves de foc (docs/95, A-2) |
| **SY7088** i les tres alimentacions (hold GPIO2, EPD GPIO23, ports GPIO5) | **a mitges**: el hold es manté i es deixa anar, i les altres dues **es tanquen** al `poweroff` | **encendre-les només mentre s'usen** (docs/90 pas 8): és la política que estalvia corrent |
| Bateria de 1150 mAh (ADC GPIO35 ×2) | **fet de codi** | la mesura amb el multímetre (docs/95, B-1) |
| Dial de tres tecles (37/38/39) | **fet** | comprovar quina és `up` (docs/95, E-1) |
| microSD (CS 4, bus compartit amb el panell, 10 MHz) | **fet i provat** | si 20 MHz també hi van (docs/95, C-2) |
| **3 ports HY2.0-4P**: A G25/G32 (I2C), B G26/G33 (DAC/ADC), C G18/G19 (UART) | **res**: no hi ha cap manera que una app toqui un GPIO | **una crida de Lua** (`gpio.*`) o res: és una decisió de política, no un driver |
| Pont USB-sèrie CP2104 o CH9102 | **fet** | la latència (docs/95, D-1) |
| Ràdio 2,4 GHz (Wi-Fi i BLE) | **fet**: `wifi`, provisioning, `ntp`, `http` | el `net.softap`, que ningú no ha demanat |
| **No hi ha** llum, ni sensor inercial, ni altaveu | **correcte**: `kCapLed` i `kCapImu` no s'anuncien mai en aquesta placa | — |

És a dir: **17 de les 19 capacitats**, i l'única que falta a aquesta placa és `imu`, que no hi és.
| Tecles: dreta, central (`PWR`), esquerra | GPIO39, 38, 37 |

### El vidre deixa de contestar: qui li talla el corrent és el driver (8/11, mesurat)

El lector d'EPUB va deixar la Paper **amb el vidre mort**: no pintava res de res i, a partir d'aquell moment, cap altra
app no podia pintar fins a reiniciar («després del reader ningú pot tocar la pantalla fins al reinici»). El mateix amb
el *splash*.

La segona tirada de la placa, amb el guard que convertia la `du` en `gc16` ja posat, va ensenyar que **la qualitat no
hi tenia res a veure**: el log diu `a a2 of 0,0 540x960 is the whole glass, and it goes up as a gc16`, la pintada surt
com a `mode 2`… i el panell mor igual, a la pintada següent:

```
[I][UI] paint 0,0 540x960 mode 7
[D][UI] a a2 of 0,0 540x960 is the whole glass, and it goes up as a gc16
[I][PANEL] paint 0,0 960x540 mode 2 at 0x1236e0 (page 0,0 540x960, 540 rows of 480 B)
[I][UI] paint 0,0 540x960 mode 2
[W][UI] the glass refused a page (0,0 540x960, gc16): the panel stopped answering
```

**I des de la 0.158.0 la línia diu el nom de la qualitat i no només el número** (8/11, demanat per l'amo):
aquella tirada es va haver de llegir amb `mode 2` i la capçalera al costat, i això és una cosa que el log no ha
de fer-te fer. Ara `hal::mode_name` (`lib/hal/include/hal/hal.h`) és l'única taula dels noms i la fan servir el
panell, la UI i l'emulador, i les tres línies es llegeixen soles:

```
[I][UI] paint 0,0 540x960 mode 3 gl16
[I][PANEL] paint 0,0 960x540 mode 3 gl16 at 0x1236e0 (page 0,0 540x960, 540 rows of 480 B)
[W][UI] the glass refused a page (12,486 516x120, du): the previous paint did not finish
```

El número s'hi queda perquè és el que viatja a la comanda del controlador (`DPY_BUF_AREA`, vegeu més avall) i
el nom és el que es llegeix.

El que va matar el vidre és **l'ordre de les coses dins de `flush()`**, i és un error meu en tres actes:

1. `flush()` **llegia `LUTAFSR`, l'esborrava i el tornava a llegir abans d'esperar** que la pintada anterior acabés.
   O sigui que els tres primers accessos SPI d'una pintada queia **mentre la pintada anterior encara movia tinta**.
2. Un controlador que està corrent `DPY_AREA` no contesta pel MISO, i aquelles lectures tornen `ffff`.
3. El driver llegia `ffff` com «el panell ha deixat de contestar» i feia el que fa amb un panell sord: **li tallava el
   corrent**. Amb la seva pròpia forma d'ona a mig fer. D'aquí no va tornar: la resta de lectures són `ffff`, els tres
   intents de `kReviveTries` s'exhaureixen i `dead_` deixa el vidre sense pintar per a tothom.

Per això passava amb el lector i amb el *splash* i amb cap altra app: són els dos únics que pinten **pàgines senceres
seguides**, i una pàgina sencera és l'única cosa que deixa el motor engegat prou temps perquè la pintada següent el
trobi treballant.

El que hi ha ara, i tot és al driver (`it8951.cpp`):

- **`wait_paint()` va el primer**, abans de tocar el controlador: fa servir la línia BUSY i el temps del mode i **cap
  SPI**.
- **Un `ffff` no compra un cicle de rail.** Abans de tallar el corrent es pregunta dues vegades més, amb 250 ms entremig
  (`kSilentTries`, `kSilentPauseMs`): un controlador que només està enfeinat torna a contestar i la placa no es mata.
- **El temps d'espera es mesura, no se suposa.** `wait_paint()` mesura quants mil·lisegons ha estat BUSY avall el panell
  després de `DPY_AREA`, i si la pintada cobria **mitja pàgina o més** aquell número passa a ser el mínim de la
  següent —només pot créixer, i un cursor que parpelleja no el toca, perquè **només s'aplica a les pintades que estan
  esperant una pàgina** (0.151.4: la primera versió el va aplicar a tot i el sistema va quedar a un quadre per segon)—.
  Es diu al log: `the panel held busy %u ms for a page (the table says %u)`.
  **Mesurat el 8/11 amb la 0.151.3: una pàgina sencera té la tinta 1051 ms**, no els 450 de la fila del fabricant.
- **`arm()` no creu un `ffff`** (0.151.2): una informació de dispositiu tota a `ffff`, una geometria més gran que
  `kMaxGlassSide` (4 096) o una imatge a `0xffffffff` són «no hi ha panell», i `revive()` torna fals en comptes de
  fer veure que l'ha recuperat.

### El driver del fabricant mana: `LUTAFSR == 0`, i `LD_IMG_END` (8/11, 0.151.6)

El `M5EPD` oficial és al disc (`OLD/PaperOS/.pio/libdeps/m5stack-paper/M5EPD`) i la seva seqüència d'una pintada és
aquesta, sense res més, **i en aquest ordre**:

1. `SetTargetMemoryAddr`: `LIS_HIGH` i després `LIS_LOW`;
2. `LD_IMG_AREA` (0x0021) amb cinc paraules: format, x, y, w, h;
3. els píxels, en paraules de 32 bits amb el CS baix;
4. **`LD_IMG_END` (0x0022)**, que tanca la càrrega (`WritePartGram4bpp`);
5. **`CheckAFSR()`**: llegeix `LUTAFSR` i espera que valgui zero, tres segons com a molt (`M5EPD_Driver.cpp:308`);
6. `DPY_BUF_AREA` (0x0037) amb set paraules: x, y, w, h, mode i l'adreça de la imatge (baixa, alta).

**La posició del `CheckAFSR` és el detall que faltava** (0.151.7): va **després de la càrrega i just abans de la comanda
de pintar**, no al començament. Un `LUTAFSR` llegit un mil·lisegon després d'un `DPY_AREA` val **zero**, perquè el motor
encara no s'ha marcat com a ocupat —ho diu el log de la placa: `engine status 0000 after the paint`—, i una espera que es
pregunta al començament de la pintada no espera res. La càrrega d'una pàgina és de dos-cents mil·lisegons d'SPI, i al
final ja diu què és.

El meu driver feia **1 amb el pin BUSY i una taula de mil·lisegons** en comptes del registre. La placa va dir com
d'equivocat era: el pin deia que una pàgina trigava 1052 ms, després 3000 (un temps esgotat), després 2613 — tres
números per a la mateixa pàgina. **El pin BUSY puja abans que el motor hagi acabat**, i per això el `LD_IMG_AREA` següent
queia a sobre d'un motor que encara llegia la imatge: així és com aquest controlador deixa de contestar.

I dues coses més que eren dolentes pel mateix motiu:

- el driver **escrivia un 1 a `LUTAFSR` abans de cada pintada** (0.118.5) perquè «la bandera no baixava mai»: no baixava
  perquè el motor no acabava mai. El fabricant només la llegeix, i ara aquí també;
- `read_register()` tornava **zero** quan la comanda no sortia, i zero és exactament el que llegeix «el motor està aturat».
  Ara torna `ffff`, que és la frase que la resta del driver entén.

Tot el que ja coincidia amb el fabricant, paraula per paraula: els prefixos (0x6000 comanda, 0x0000 dada, 0x1000
lectura), els codis (0x0021, 0x0022, 0x0034, 0x1224), el format de píxel (`B_ENDIAN`, 4 bpp, rotació 0), el VCOM (0x0039,
0x0001, 2300), el registre d'escriptura empaquetada, l'adreça de la imatge (0x001236E0), l'SPI a 10 MHz en mode 0 i el
BUSY actiu baix.

### Una lectura que falla no és un panell que call (8/11, 0.151.8)

`read_register()` tornava un número passés el que passés, i quan aquell número es va fer `ffff` (0.151.6) una **lectura
fallida** es va tornar indistingible d'un **panell que no contesta** — i la resposta d'aquest driver a un panell que no
contesta és **tallar-li el corrent**. El lector pinta el vidre sencer dues vegades en arrencar; la segona pintada demana
el registre un mil·lisegon després que la primera hagi sortit, el bus encara està ocupat per la càrrega de la segona
pàgina, la lectura falla, i el corrent es talla a un panell que estava bé.

Ara:

- **`read_register(reg, value)` diu si ha llegit**. Una lectura fallida és un reintent de l'espera i **mai** un cicle de
  rail. Només una lectura amb èxit que valgui `ffff` és silenci, i el silenci vol **tres** lectures així;
- **l'espera té un terra, i el terra d'una pàgina és el temps mesurat d'una pàgina**: la placa va dir **1051 i 1052 ms**
  per a una pàgina sencera, dues vegades. El driver comença amb 1050 ms i només el pot fer créixer amb el que el panell
  diu de si mateix (`a page held the engine %u ms`). Una pàgina que arriba un mil·lisegon després d'una altra **no pot**
  carregar la imatge dins d'un motor que encara llegeix l'anterior;
- **l'espera es pregunta dues vegades**: abans de carregar la imatge i abans de `DPY_BUF_AREA` (el lloc del fabricant),
  i `idle()` pregunta amb el mateix terra.

### El disc es llegeix amb el vidre quiet (8/11, 0.151.9)

Els set logs d'aquesta tarda tenen tots el mateix moment de la mort: **la pintada que falla és sempre la primera que ve
després que l'app hagi llegit el disc**. Les cares de `/fonts` (flash) i el camí dels llibres (`epub.books`, flash **i
targeta**) es llegeixen mentre la rentada de tota la pàgina encara té la forma d'ona en marxa —més d'un segon—, i la
pintada següent troba el controlador en `ffff`. A l'arrencada, en canvi, entre el splash i la barra no hi ha cap lectura,
i tot va bé.

Per això el lector ara fa la feina lenta **abans** de demanar el vidre sencer: les dues cares, la llista de llibres, i
aleshores `ui.full_screen(true)` i la pàgina. L'`on_resize` que arriba després no torna a tocar el disc (`shelf_read`).

Això és la hipòtesi amb més evidència que tenim i **no està provada**: si el vidre aguanta amb el lector endreçat, la
causa és aquesta i la regla ha de passar al nucli (cap lectura de disc mentre `display::idle()` sigui fals després d'una
pintada gran); si no aguanta, el següent pas és l'SPI: qui té el bus i el CS entre `give_bus()` i la lectura següent.

### El que encara no se sap (8/11, i és el que toca mesurar)

En tres tirades seguides el vidre mor **entre les dues pintades de l'arrencada d'una app**: la rentada de tota la pàgina
puja (el panell l'accepta), l'app arrenca, i la pintada següent troba `ffff` **abans d'enviar res**. Entre aquestes dues
pintades el lector fa exactament dues coses pesades: camina els llibres (`epub.books`, que passa per la **flash i la
targeta**) i carrega **dues cares** de `/fonts`. Cap pintada nostra s'està movent en aquell moment, i tot i així el
controlador deixa de contestar: o es reinicia, o perd l'alimentació.

Els candidats, per ordre: **la targeta SD, que comparteix el bus SPI amb el panell** (i que es llegeix just en aquell
moment), i les dues cares. L'experiment que ho separa és de dos minuts i no necessita res més que la placa:

1. `splash boot` — una pàgina sencera i cap app: ha de pujar.
2. `ls /epub` — camina la flash i la targeta i no pinta res.
3. `splash boot` una altra vegada — si ara el vidre no contesta, la culpa és de la targeta; si puja, no ho és.
4. I `run reader` un cop **amb la targeta fora** del slot (`/cfg` cau a la flash i el lector arrenca igual).

Mentrestant, el que sí que està arreglat (0.151.5) és que un vidre mort **no costa res**: `flush()` el refusa abans
d'esperar, `engine_over()` diu que no hi ha tinta en moviment, i la frase d'una pàgina refusada es diu **una vegada
mentre no canviï el motiu** — abans, cada volta del sistema pagava tres segons i escopia la mateixa advertència.

I una regla que es queda encara que no fos la culpable: **una `du` no cobreix tota la pàgina**. La forma d'ona de dos
nivells és *parcial* i una pàgina sencera és una rentada; el nucli converteix en `gc16` qualsevol `du`, `du4` o `a2`
que cobreixi set vuitens del vidre o més (`ui.cpp`, `paint()`), i el lector demana `gc16` a la seva rentada de
prestatge. El llindar és generós a posta, perquè un bloc de text que omple la vista i el rellotge de la barra
segueixin sent `du`.

### Apagar-se de debò: el son profund d'aquesta placa no és un son

El mapa de pins del fabricant té una columna `INT` a la taula de la I2C interna, i només la té
plena la GT911 (GPIO36). La BM8563 hi té una barra, i durant un temps aquí es va llegir com «la seva
alarma no es pot fer servir». **És fals a mitges**: no arriba a un GPIO, però sí al circuit
d'alimentació. La llibreria del fabricant ho diu sense embuts:

```
M5EPD::shutdown(int seconds)  =  RTC.clearIRQ(); RTC.setAlarmIRQ(seconds); disableMainPower();
```

`disableMainPower()` és **baixar GPIO2**, el mateix pin que el HAL posa alt perquè la placa no
s'apagui sola. O sigui que:

- **`sleep deep` aquí apaga la placa:** s'arma el xip (`Bm8563::arm_at`, amb el compte enrere o
  l'alarma de rellotge segons què arribi més lluny i amb més exactitud), es baixa GPIO2, i la placa es
  queda sense corrent. La pila de botó manté el rellotge comptant i el seu `INT` torna a encendre el
  SY7088 a l'hora demanada: el pin és de **drenatge obert**, o sigui que amb la placa sense corrent
  encara pot baixar la línia, que és exactament el que el circuit d'alimentació necessita. És el mínim
  consum que aquesta placa pot fer, i és el que demana la regla d'energia del README.
- **Amb el cable posat la placa no es pot apagar** (ho diu el fabricant): baixar GPIO2 no la fa caure,
  i el hold es torna a **pujar de seguida** perquè el son que ve és el del xip i la placa no ha de
  quedar penjada del cable per seguir encesa —un cable que parpelleja és una placa que torna sola i
  que no arriba mai a la seva hora—. Cau al son profund del xip, que desperta amb el seu
  temporitzador. No es perd res: l'hora és al xip.
- **L'hora del xip s'alinea abans d'armar-lo.** Mentre la placa va, ningú no escriu el xip (només
  s'hi escriu quan algú posa l'època), o sigui que pot estar dies enrere de l'hora que el sistema
  dona a les apps. Com que la data demanada s'ha expressat en l'hora del sistema, s'hi escriu
  aquella hora abans d'armar: sinó la placa es quedaria apagada el temps equivocat.
- **Tres guardes abans de tallar el corrent**, i cada una és una placa que no tornaria: que hi hagi
  una hora per escriure-hi (una placa que ningú no ha posat no pot armar cap espera, i una pila morta
  no sonaria mai), que l'espera sigui **menys d'un dia** (més enllà, el xip no sap expressar-la), i
  que hi hagi alguna cosa a esperar.
- **El xip té dues maneres d'avisar, i s'usa la més exacta que arribi** (`hal/alarm.h`):
  - el **comptador de compte enrere** (`0x0E` + `0x0F`), amb un tic per segon fins a **255 s** i un
    tic per minut fins a **255 minuts** (4 h 15 min) — és el que fa que una alarma a 30 s soni al
    segon i no al minut;
  - l'**alarma de rellotge** (`0x09`–`0x0C`, hora i minut) per a esperes de més de quatre hores, que
    s'arrodoneix **cap amunt**: despertar-se abans d'hora faria que la placa tornés a armar la
    mateixa hora i minut, i això és l'endemà;
  - i per a una espera **de més d'un dia** no hi ha res més, però tampoc no cal: s'arma la primera
    coincidència, la placa es desperta abans d'hora, troba que no toca i **torna a armar**. El quars
    compta igual i el preu és un arrencada de més per dia, que és menys que tenir la placa encesa
    esperant. **L'app no es dona per desperta en una tanda**: el nucli desa l'hora que falta, no la
    restaura i s'apaga un altre cop (docs/60).
- **Qui decideix apagar-se no és una app: és el nucli.** A cada torn, `kernel::power` mira si hi ha
  una alarma pendent i si ningú no fa servir la placa —la quietud que tria la persona a *Sleep
  after*, cap app oberta i cap `keep_awake`— i, si l'espera és de **vint segons o més**, s'apaga
  fins a aquella alarma. Amb menys de vint segons es queda despert: un despert d'una apagada és un
  arrencada, i la baixada sola ja en gasta uns quants. `power idle off` ho desactiva mentre una
  persona treballa al prompt. **Sense cap alarma a la cua baixa igualment, fins a la tecla** (0.190.12).
- **Qui va despertar-ho**: després d'una apagada, un despert per alarma i una premuda del botó `PWR`
  són el mateix arrencada. L'únic que els distingeix és el motiu del despert del xip, que es llegeix
  **abans** de desarmar-lo (`RtcClock::woke_by_alarm`), i des de la 0.190.19 la primera línia del
  registre el diu amb el que vol dir: `back from a deep sleep, woken by the clock chip: an alarm,
  nobody in front, the glass is not touched` o `… woken by the key of the dial: a person, the page
  comes back` (docs/60, docs/90).

El que encara no està provat a la placa: que el corrent caigui de debò i que l'alarma el torni a
pujar. És la primera cosa de la llista de mesures de `docs/90`.

### `poweroff`: apagar sense tornar

`sleep deep` apaga la placa **perquè torni**; `poweroff` l'apaga i no arma res. La seqüència no és
només baixar GPIO2, i és la que fa servir el firmware de fàbrica del fabricant
(`M5Paper_FactoryTest`, `Shutdown()` a `global_setting.cpp`):

```
fflush  →  espera 600 ms  →  REPÒS DEL PANELL  →  GPIO23 = 0  →  GPIO5 = 0  →  GPIO2 = 0  →  esp_deep_sleep_start()
```

Les dues primeres són **l'alimentació del panell** i la dels **ports HY2.0**; l'última és el xip
posat a dormir, perquè amb el cable posat el corrent no cau i la placa ha de callar igualment. La
`M5EPD::shutdown()` de la llibreria, la que no té hora, només fa `disableMainPower()`.

**El repòs del panell és el pas que faltava** (0.183.0, i és el primer de la `Shutdown()` del
fabricant): `M5.EPD.Sleep()` escriu **`IT8951_TCON_SLEEP`** (la comanda `0x0003`, sense arguments) al
controlador abans que el seu rail baixi — un controlador despert sobre una alimentació que se'n va és
un controlador demanant el que ja no té, i la imatge del vidre s'hi queda perquè és pigment i no
memòria. És `hal::ISurface::rest()`: la placa la té a `It8951::rest`, l'emulador diu la línia i **es
nega a pintar-hi després** (`the panel has gone to sleep`), i la placa la crida des de
`PaperPower::power_off()` amb el vidre que li passa `PaperPlatform::display()`. **El son profund no
la fa servir**: baixa l'alimentació principal i el panell mor amb ella.

L'única cosa que s'hi afegeix és **desarmar la BM8563 abans**: la `shutdown()` de la llibreria no
mira l'alarma, i una que vingués d'un son anterior tornaria a encendre una placa que hom ha demanat
apagada. La seva pròpia `shutdown(seconds)` sí que comença amb `RTC.clearIRQ()`, o sigui que la
llibreria també ho fa quan pensa en el rellotge.

I com que el son profund no té cap font de despertar, **l'única manera de tornar-la a encendre és el
botó** (o treure i posar el cable).

El **CS del panell (GPIO15) s'ha de posar alt abans de tocar el bus**: és un pin de *strapping* que
la placa porta a baix, o sigui que l'IT8951E arrenca **seleccionat** i comparteix MISO amb la targeta.
El HAL el deselecciona a l'arrencada (docs/90, pas 7).

**El que canvia entre v1.0 i v1.1**, i és tot:

| | v1.0 (SKU K049, descatalogada) | v1.1 (SKU K049-B) |
|---|---|---|
| Panell | **ED047TC1**, rígid | **ET047TC1**, flexible |
| Pont USB-sèrie | **CP2104** | **CP2104 o CH9102** (el fabricant posa l'un o l'altre) |
| Pes | 87,1 g | 81,6 g |
| Consum anunciat en repòs (`RTC` sol) | — | 3,7 V a **10 µA** |

**I el que no canvia**: el xip, la flash, la PSRAM, el controlador del panell (**IT8951E** als dos), el
toc, el rellotge, el sensor, l'EEPROM, la bateria i **tot el mapa de pins**. Per això hi ha **un sol
entorn i un sol firmware**: la diferència del panell viu dins de la flash del propi IT8951 (la forma
d'ona i el VCOM els té ell) i la del pont USB-sèrie és un controlador del PC, no una línia de codi.
L'única cosa que s'ha de vigilar és la del pont: si el port no apareix, és el driver del CP2104 o del
CH9102, no el firmware.

**Què hi ha avui en aquesta placa** (docs/90): consola, LittleFS, NVS, **el rellotge BM8563 amb pila**
(l'única hora que sobreviu a treure el cable), les dues fondúries de son amb el despert pel
temporitzador del RTC, la velocitat del processador, **les tres tecles** (docs/30), **la ràdio** —la
mateixa de l'ATOM, perquè és la del xip: `wifi`, `provision`, `ntp` i `http`—, **provada en aquest
maquinari i funcionant** (31/10), **la targeta microSD** quan n'hi ha una al slot (SPI: CS 4,
compartint SCK/MOSI/MISO amb el panell) i **la bateria**, que es llegeix del divisor de GPIO35.
**No hi és encara** el panell (IT8951E) ni el toc (GT911): la taula de capacitats ho diu en comptes
de prometre-ho. I dues coses estan escrites però **no verificades en aquest maquinari**: que el
`mv` de la bateria quadri amb un multímetre, i que l'hora segueixi allà després de desendollar-lo.

**Què està provat i què no**: `pio run -e m5-paper` **compila net** (zero avisos propis, docs/75) i el
binari que en surt porta la identitat del Paper i cap de les de l'ATOM. **S'ha flashejat i arrenca**
(31/10 amb la 0.6.0 i l'1/11 amb la 0.10.1): el banner diu `lunokOS <versió>  board m5stack-paper`, el
prompt respon, `caps` dona **15 de 18** amb bateria i targeta dins (12 de 18 amb la 0.6.0, que encara
no tenia ni el sensor ni el `led`), `mounts` llista `/sd` amb **15 193 MB**, `ls sd` el llegeix, `cfg` diu la
targeta, `env.read()` dona temperatura i humitat, i **la ràdio funciona**: l'`INet` d'aquesta placa està
provat en aquest maquinari (31/10).
El que **encara no s'ha vist** en aquest maquinari és el panell i el toc; el que s'ha vist i s'ha
verificat és a la llista de dalt, amb el que queda pendent dit allà mateix.

**El pont USB-sèrie: quin és, i com saber-ho.** És un xip que hi ha entre l'USB i la UART del ESP32, i
**el firmware no el pot veure**: no hi ha cap línia de dades entre ells més enllà de TX i RX, ni I2C ni
cap GPIO que el connecti al xip. Des del PC sí que es veu, i és el que decideix tres coses:

| | CP2104 (Silicon Labs, `10c4`) | CH9102 (WCH, `1a86`) |
|---|---|---|
| Driver de Linux | `cp210x`, **al nucli des de sempre** | **CDC-ACM** (`cdc_acm`, al nucli també), o el `ch343` de WCH |
| El port | `/dev/ttyUSB0` | `/dev/ttyACM0` (o `ttyCH343USB0` amb el driver de WCH) |
| Velocitat màxima | 2 Mbaud | 4 Mbaud |

A 115 200 i a 460 800 —les que fem servir— els dos van sobradament, i el circuit de reseteig per
DTR/RTS és el mateix. La diferència pràctica és **el nom del port** i **el driver**: si la placa no
apareix o una pujada de firmware peta, és això i no el firmware.

Per saber-ho: `tools/serial_bridge.py` ho diu d'una línia, sense obrir el port,

```
$ tools/serial_bridge.py
/dev/ttyUSB0: Silicon Labs CP2104 (10c4:ea60) driver cp210x
```

o a mà, `lsusb` (`10c4:ea60` és el CP2104 i `1a86:…` un WCH) i `ls -l /dev/serial/by-id/`, que dona
el nom del pont i el número de sèrie de la unitat.

**La discrepància de les tecles, tancada** (5/12): la llibreria del fabricant té els noms de les tecles en dos llocs i no
diuen el mateix —`M5EPD.h` defineix `KEY_RIGHT_PIN 39` i `KEY_LEFT_PIN 37`, i el README de la mateixa llibreria diu
dreta=37 i esquerra=39—. **L'amo ho ha confirmat amb la placa a la mà: el que diu el codi és el que és** —37 amunt, 39
avall, i 38 el centre, que és també l'encesa—, o sigui que mana el capçalari del fabricant i el seu README està
equivocat.

## Fitxa: emulador (PC)

| | |
|---|---|
| Nom (`sys.board`) | El model que se li ha dit que sigui: `m5stack-atom` (per defecte), `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala` o **`lilygo-t5s3-epaper-pro`**. Mai `emulator`, que no és cap placa (docs/85) |
| Plataforma | POSIX (Linux) |
| RAM | La del PC, però **limitada al mateix sostre que la placa** |
| Fitxers | Un directori del disc (`emulator/`) amb `littlefs/` i `nvs/`, i una targeta amb `--sd` |
| Rellotge | El del PC, o virtual (`--time-scale`, `--now`) |
| Consola | stdin/stdout en mode cru |
| Xarxa, energia i sensor | **De mentida i ho diuen**, tret de la pàgina, que la baixa `curl` de la xarxa d'aquesta màquina (docs/85) |
| Pantalla | No |

Els detalls de cada mentida són a `85 · Emulador`.

## Afegir una placa

1. Si la placa comparteix xip amb una altra (com el Matrix amb el Lite), no es copia res: es fa servir
   `lib/hal_esp32/` i el que queda és el que la placa decideix. Si no comparteix HAL amb cap altra,
   `lib/hal_<id>/` amb el seu `library.json` i les seves dependències al `library.json`.
2. Escriure `lib/board_<id>/include/board/identity.h` amb el nom, la família, `emulator()` a `false`,
   els llums que té de debò i si porta sensor, i `impl.h` amb les capçaleres d'aquesta placa i de la seva
   PAL.
3. Implementar `IPlatform` i les interfícies que la placa tingui de debò. Les que no, `nullptr`.
4. Afegir un `[env:<id>]` a `platformio.ini` amb el seu `-Ilib/board_<id>/include`, el seu `lib_ignore`
   (**totes** les altres identitats) i la PAL que correspongui. Si PlatformIO no coneix la placa, es
   descriu a `boards/<id>.json` i el `[platformio]` ja porta `boards_dir = boards`: així la definició
   viatja amb el projecte i no depèn de la versió de la plataforma (el Paper és aquest cas).
5. Afegir la fitxa en aquest document i la fila a la taula de capacitats.
6. Dir la veritat a la fitxa: què s'ha provat i què no. Una placa que només compila no «funciona».

## Regles per a qui escriu un controlador

- **Mai** cridar `lua_*`: el HAL no sap que hi hagi un intèrpret.
- **Mai** bloquejar la tasca del nucli més del que costa una operació de maquinari; el que triga va a una
  tasca auxiliar i torna com a esdeveniment o promesa.
- **Mai** reservar memòria dinàmica: buffers fixos, i si no n'hi ha, error.
- Els errors es tornen com a valor, no s'amaguen.
- Una lectura de maquinari no es repeteix en bucle dins d'una crida: si el xip no respon, es diu.
- Un controlador no decideix **què** s'ha de fer amb el maquinari; això és del nucli. El driver diu què
  pot fer i quant costa.

## L'mDNS, a tota banda amb ràdio (1.1.9)

L'amo: *«MDNS PER TOTES LES PLAQUES QUE TINGUIN WIFI»*. **No és maquinari nou i no és cap peça per banda**: el component
`espressif/mdns` viatja al projecte i el que cada entorn declara amb `-DLUNOK_MDNS=1` és que l'engega. `esp32_mdns()` el dona
només si el capçol hi és (`__has_include(<mdns.h>)`), o sigui que una banda que no el declari no trenca res: el que fa és
**no oferir** la taula `mdns` a Lua, i una app que la demani al manifest es refusa amb el seu motiu (`needs the mDNS
announcement, which this band does not carry (LUNOK_MDNS)`), que és el que va passar amb l'app `cameras` al T5S3 abans
d'aquesta línia (docs/30, docs/40).
