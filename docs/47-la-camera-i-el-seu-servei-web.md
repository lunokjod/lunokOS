# 47 — La càmera i el seu servei web (1.1.18)

*La TimerCamera-F, que fa fotos a qui li demani i ho diu a la xarxa.* Aquest document és el contracte sencer: **què s'encén, quina
clau surt, quin camí contesta què, què vol dir cada número d'error i com un altre lunokOS la troba**. El codi és a
`lib/hal_esp32/src/esp32_{web,mdns,camera}.cpp` (el maquinari), `lib/kernel/src/{web,camera,mdns}.cpp` (la política) i
`apps/camera_on_demand/` (l'app) — docs/30 té les taules de Lua i docs/50 el HAL.

## 1. Què fa l'app, en ordre

1. **Mira si té càmera.** `sys.caps().camera` i la taula `camera`; una placa que no en té ho diu i s'acaba, i el `needs` del
   manifest la refusa abans. **La capacitat la declara la placa** (`kCapCamera` a `lib/hal_timercam`): el sensor va soldat i el
   driver és al build, i una placa que no la declari es refusa ella mateixa amb `needs camera and this board has not got it`.
2. **El nom.** `sys.name()` → `lunokOS-A1B2`, **el mateix que fa servir el teclat de Bluetooth** i sense Bluetooth pel mig: surt
   dels dos darrers bytes de l'eFuse del xip (`hal::the_board_name`, docs/50).
3. **La clau.** `fs.data('key')`; si no hi és, `crypto.random(32)` → `crypto.b64(..., {url = true, pad = false})` →
   **43 caràcters** i es desa. La clau **sobreviu a un reinici** perquè la URL que una altra placa ha apuntat segueixi servint.
4. **La xarxa.** La clau del wifi del panell (el tallafocs) s'obre si era tancada —l'app és `admin` per això— i es connecta amb
   `net.connect_stored():await()`. Si no puja, torna a provar amb espera creixent (5 s, 10, 20…). **La promesa s'espera de
   debò** (0.1.3): `net.connect_stored()` sense `:await()` no connecta res i el que torna no és el resultat —l'app deia
   `the network did not come up (1): nil` per sempre—, i els errors d'una promesa arriben com a llançament, o sigui que van dins
   d'un `pcall` i el codi (`E_NONET`, `E_TIMEOUT`) és el que es llegeix al consola (docs/30). I **una placa sense cap xarxa
   desada ho diu abans de gastar dos minuts i mig** en intents: `wifi add <nom> <clau>` una vegada i la càmera puja sola.
4 bis. **I la placa arrenca aquesta app i no una altra** (1.1.22): la banda compila `-DLUNOK_HOME_APP="camera_on_demand"` **i**
   `-DLUNOK_HOME_FIXED=1`, o sigui que el nom del build mana sobre la memòria (`cfg/home` no es llegeix) i `cfg home` refusa el
   canvi. Una càmera penjada en un racó no té ningú que li escrigui una comanda, i aquesta placa havia arrencat al prompt amb la
   memòria d'una vida anterior (docs/30, docs/40).
5. **El servidor.** `web.start{port = 443, key = <la clau>}` → HTTPS amb el certificat de la placa.
6. **L'anunci.** `mdns.start(nom)` i `mdns.service('_lunokcam', '_tcp', 443, {...})`.
7. **Pel consola**: el nom, la IP (`net.ip()`), **la clau**, la URL sencera i la petjada del certificat. Aquesta placa no té
   pantalla i el consola és l'única manera de llegir-les.
8. **El bucle**: `web.poll()` cada 100 ms (les rutes que l'app hagi pres) i el sensor s'adorm sol.

```
$ run camera_on_demand
camera: name   lunokOS-C53A.local
camera: ip     192.168.1.42
camera: key    pW7DkW6l4X5IScQD_otM1wd0XoBo3giVSrh2VlWmiK4
camera: url    https://lunokOS-C53A.local/take_picture/?key=pW7DkW6l4X5IScQD_otM1wd0XoBo3giVSrh2VlWmiK4
camera: cert   3A:0F:…
```

## 2. Les dues meitats del servei

| On | Què hi ha | Corre a |
|---|---|---|
| `hal::IWebServer` (`esp_https_server`) | la connexió, el certificat, l'enviament a trossos | la **tasca del servidor** |
| `kernel::web` | la clau, els intents dolents, els camins de dins, els comptadors | la tasca del servidor |
| `kernel::web` (pompat) | les rutes que **l'app** ha pres | el **torn de l'app** |

**La foto no passa mai per Lua.** `/take_picture/` la contesta el nucli dins la tasca del servidor amb el fotograma de la PSRAM
enviat a trossos i tornat al driver de seguida: una string de cent kilobytes al heap d'una app és el forat que va matar el Paint
amb la captura d'un dibuix (docs/75).

**Les rutes de l'app** (`web.route('GET', '/la_meva', fn)`) es contesten amb el **pompat**: el servidor deixa la petició aparcada i
espera dos segons; el torn de l'app crida `web.poll()`, que crida la funció de Lua i torna la resposta. Si l'app no gira, **503**.
És el preu de no cridar Lua des de dues tasques alhora.

## 3. La clau

- **Trenta-dos bytes** del generador del xip, en **base64url sense `=`** → 43 caràcters de `[A-Za-z0-9_-]`. El base64 normal
  porta `+` i `/`, que dins d'una query es trenquen (`+` és un espai) — per això `crypto.b64` té l'alfabet d'URL per defecte.
- **Viatja a la URL**: `?key=…` i enlloc més. **No hi ha cap capçalera** (`X-Lunok-Key` o una altra): `hal::WebRequest` no
  en porta, i `kernel::web` llegeix la *query* i prou, o sigui que una clau que arribi en una capçalera no compta i la
  resposta és `401 E_KEY`. La pàgina de `/` la desa al `localStorage` del navegador quan s'hi arriba amb `?key=`, que és el
  que fa que no s'hagi d'escriure a cada foto (més avall).
- **La comparació és en temps constant**: el que es mesura no és quant triga una clau dolenta sinó la que s'assembla a la bona.
- **Tres intents dolents del mateix client i el port es tanca deu segons per a ell** → `429`. Dues entrades de taula n'hi ha prou:
  una casa no és un servidor i el que això atura és una endevinalla.
- **`/rotate_key/`** en fa una de nova, la desa on l'app va dir (`web.start{... , path = ...}`, que l'app passa com
  `fs.data('key')`) i la imprimeix pel consola. **La vella deixa de servir a l'instant** i la nova sobreviu al reinici: el nucli
  resol el camí pel VFS del sistema i l'escriu al volum que toqui (docs/70).
- **La clau no s'anuncia mai per mDNS**: el que viatja en un TXT el llegeix qualsevol de la xarxa. Ho refusen **les dues** portes
  (`kernel::mdns` i el HAL).

## 4. Els endpoints

Tots porten `key`. Tots contesten `application/json` amb `{"error": "E_…", "message": "…"}` quan alguna cosa no va.

### `GET /`

**La pàgina per usar-la des d'un navegador** (1.1.8). No és una línia d'estat: porta el nom i la IP de la placa, la foto, els
botons de **fer una foto** i de **veure-hi en directe** (l'MJPEG de `/stream/`), la mida, la qualitat, el flaix, el mirall i el
gir, i la taula sencera del sensor a sota. **La clau es queda al navegador** (`localStorage`) quan s'arriba amb `?key=…`, i la
pàgina fa la primera foto tota sola.

La pàgina és una cadena del build i **no passa per cap coixí de resposta**: el que es copia és el punter i la llargada, o sigui
que quatre kilobytes de pàgina no costen ni un byte de RAM (docs/75). I si algú mira per què el navegador es queixava:
`CONFIG_HTTPD_MAX_REQ_HDR_LEN` era **512 bytes**, i una petició de debò —`User-Agent`, `Accept`, `Accept-Language`,
`Accept-Encoding`, `Cookie`— no hi cap: el servidor contestava **`431`** al `/favicon.ico` que el navegador demana tot seguit.
Ara són **2048**.

La pàgina de controls (HTML+JS del firmware, ~1,2 KB): un camp per la clau (es desa a `localStorage`), un botó que carrega
`/take_picture/` en un `<img>` i l'estat de la placa en text. Serveix per comprovar la càmera amb un navegador i res més.

### `GET /status/`

El que la placa sap de si mateixa.

```json
{"name":"lunokOS-C53A","board":"m5-timer-camera-f","version":"1.1.0","uptime_ms":32882,
 "wifi":{"ssid":"casa","rssi":-52,"ip":"192.168.1.42"},
 "camera":{"ready":true,"sensor":"OV3660","size":"svga","quality":12,"pictures":3,"asleep":false,
           "width":800,"height":600},
 "web":{"port":443,"tls":true,"requests":9,"pictures":3,"refused":1,"timeouts":0,"bytes_out":27104,
        "fingerprint":"3A:0F:…"}}
```

`asleep` és cert quan el sensor s'ha adormit per inactivitat: la primera foto després triga el que triga a obrir-se.
`refused` compta les claus dolentes i `timeouts` les rutes de l'app que no han contestat.

### `GET /take_picture/`

Una foto. **`image/jpeg`**, amb `Content-Disposition: inline; filename="picture.jpg"` i `X-Capture-Ms` amb el que ha trigat.

| Paràmetre | Valors | Per defecte |
|---|---|---|
| `size` | `qqvga` (160×120), `qvga` (320×240), `vga` (640×480), `svga` (800×600), `xga` (1024×768), `uxga` (1600×1200) | la que ja té |
| `quality` | `0`–`63`, **més baix és més bo i més gran** | 12 |
| `flash` | `0` o `1`: el LED de la placa mentre es fa la foto | 0 |

Un canvi de `size` **torna a obrir el sensor** (el driver no el canvia sense tornar-li els buffers) i la foto següent surt amb la
mida nova. Una segona petició mentre n'hi ha una d'oberta no espera: **`409 E_BUSY`**, perquè el sensor té un sol camí DVP.

**I per això un client no demana `size`** (0.3.2): demanar-lo és fer-li tancar i tornar a obrir el sensor a cada foto, i un sensor
que es reobre a mig camí és un `500 E_CAMERA` que la càmera no tenia cap problema a donar. La mida és de la càmera, i el client
llegeix la que ella anuncia al TXT (`shot=svga`); l'app `cameras` fa `?key=…` i res més.

### `GET /stream/`

MJPEG: `multipart/x-mixed-replace; boundary=lunokframe`, una part per fotograma.

| Paràmetre | Valors | Per defecte |
|---|---|---|
| `seconds` | `1`–`300` | 15 |
| `fps` | `1`–`10` | 5 |
| `size`, `quality` | com a `/take_picture/` | els de la placa |

La connexió la tanca el client, o el sostre de segons. **Mentre dura, la càmera no s'adorm** i l'app ha de ser en primer pla (el
pompat no hi és, però el sensor sí). Amb `curl`: `curl -s "https://…/stream/?key=…&seconds=5" -o out.mjpeg`.

### `GET /control/`

Llegeix o escriu els comandaments del sensor. Cada **camp de la query** que sigui un comandament s'escriu; el que no ho sigui es
refusa amb el seu nom (`400 E_PARAM`). `reset=1` torna tots els valors al seu lloc. La resposta és **sempre la taula sencera**,
que és el que una pàgina torna a pintar.

**La taula és una de sola** (`hal/camera.cpp`, `camera_knob_range`): la mateixa que fa servir `camera.set` a Lua.

| Nom | Rang | Què és |
|---|---|---|
| `quality` | 0–63 | la compressió JPEG (més baix, més bo) |
| `brightness` | −2–2 | la llum |
| `contrast` | −2–2 | el contrast |
| `saturation` | −2–2 | el color |
| `sharpness` | −2–2 | l'agentor |
| `denoise` | 0–4 | el llevat de soroll |
| `special_effect` | 0–6 | cap, negatiu, gris, vermell, verd, blau, sèpia |
| `wb_mode` | 0–4 | blanc automàtic, sol, núvol, oficina, casa |
| `awb`, `awb_gain` | 0–1 | el balanç de blanc i la seva ganancia |
| `aec`, `aec2` | 0–1 | l'exposició automàtica |
| `ae_level` | −2–2 | el nivell de l'exposició |
| `aec_value` | 0–1200 | l'exposició a mà (amb `aec` a 0) |
| `agc`, `agc_gain` | 0–1 / 0–30 | la ganancia automàtica |
| `gainceiling` | 0–6 | el sostre de la ganancia (2×…128×) |
| `bpc`, `wpc` | 0–1 | els punts negres i blancs |
| `raw_gma`, `lenc` | 0–1 | la correcció de gamma i de lent |
| `hmirror`, `vflip` | 0–1 | el mirall i el gir |
| `dcw` | 0–1 | el retall de la finestra |
| `colorbar` | 0–1 | les barres de color del xip, per provar el camí |

Els rangs són els que el driver accepta, i **l'última paraula és del sensor**: `camera_set` contesta que no si el xip refusa el
número, i llavors la resposta és `400 E_CAMERA` amb el nom del comandament.

### `POST /rotate_key/`

Clau nova. Resposta `{"key": "…", "url": "https://nom.local/take_picture/?key=…"}` i la clau pel consola.

### `POST /reboot/`

`202 {"reboot": true}` i la placa reinicia mig segon després (la resposta surt abans).

### `GET /favicon.ico` → `204`. Qualsevol altre camí → `404 E_PATH`.

### Els números d'error

| Codi | `error` | Vol dir |
|---|---|---|
| 400 | `E_PARAM` | un paràmetre que no és el que ha de ser (una mida, un rang, un nom que no és cap comandament) |
| 401 | `E_KEY` | la clau no hi és o no és la d'aquesta placa |
| 404 | `E_PATH` | no hi ha cap pàgina en aquell camí |
| 405 | `E_METHOD` | el camí hi és i el mètode no (una foto és un GET, una clau nova és un POST) |
| 409 | `E_BUSY` | **una altra petició té el fotograma** (només això) |
| 503 | `E_NOFRAME` | el sensor no ha donat cap fotograma en cinc segons, **amb el que el HAL hagi vist a dins** |
| 429 | `E_TOO_MANY` | tres claus dolentes d'aquest client: deu segons |
| 500 | `E_CAMERA` | el sensor no s'ha obert o ha refusat el número |
| 500 | `E_WEB` | no s'ha pogut fer la clau nova |
| 503 | `E_APP` | una pàgina de l'app i el seu torn no ha arribat a temps |

## 5. El certificat i el port 80

- **El certificat és de la placa**: una **EC P-256** feta amb mbedTLS al **primer arrencada** (`/cfg/web.crt` i `/cfg/web.key` al
  disc), amb el nom de la placa a `CN` i a `SAN`, `CA:TRUE` de fondària zero i una `key_usage` de signar i de firmar certificats.
  Deu anys de vida, i prou per a un aparell d'una casa. **No porta `ext_key_usage`**: mbedTLS el vol com un OID en DER i no com el text `serverAuth`, i una extensió escrita amb
  el text deixa un certificat que pot no parsejar-se —o sigui un servidor que no arrenca— per una cosa que el `key_usage` ja diu.
- **Porta número de sèrie**, i això no és un detall: `mbedtls_x509write_crt_der` **no obliga** a posar-ne i, si no n'hi ha, escriu
  un `INTEGER` de **longitud zero**, que **no és DER vàlid**. El navegador, davant d'un certificat mal escrit, dona
  `SEC_ERROR_BAD_DER` (`nssBadCert`) i **no ofereix ni el botó d'acceptar el risc**: sembla que no et vulgui deixar passar i el que
  passa és que el certificat està trencat. És el que va ensenyar l'1.1.0 i el que arregla l'1.1.1: vuit bytes de l'entropia del
  xip amb el primer bit a zero (un enter positiu, RFC 5280 §4.1.2.2).
- **És una CA de si mateix** (`CA:TRUE`, fondària zero) i la `key_usage` és signar **i firmar certificats**, que és el que fa
  `openssl req -x509`. Un autosignat que es declara només servidor és un certificat que el navegador no deixa ni afegir a la
  llista de confiança, perquè no pot firmar el que ell mateix és.
- **El `SAN` porta el nom de la placa, el nom amb `.local` i la seva adreça**: el navegador compara el que hi ha a la barra amb
  el `SAN`, o sigui que `https://lunokOS-XXXX.local/` amb un certificat que només diu `lunokOS-XXXX` **no casa**, i
  `https://192.168.x.y/` amb un que no porta cap adreça tampoc. L'adreça pot canviar amb el DHCP del router i els noms hi són
  igualment. **Per això l'app aixeca el servidor *després* de la xarxa**: el certificat es fa al primer arrencada i, si es fes
  abans de la wifi, es quedaria sense adreça per sempre més.
- **El certificat que no és el que aquesta versió escriu es torna a fer sol**: a l'arrencada es llegeix el del disc i, si li
  falta **la sèrie**, **`CA:TRUE`** o **el nom `.local`** (o si no es pot llegir), se'n fa un de nou i s'escriu a sobre dels dos
  fitxers. Una placa gravada amb l'1.1.0 porta el certificat dolent al disc i
  **no cal esborrar res**: el primer `run` de l'1.1.1 el canvia i surt `[W][WEB] the certificate on the disk is not one a browser
  can be told to accept: a new one is made`. La comprovació és la sèrie i **no si el PEM es pot llegir**: `mbedtls_x509_crt_parse`
  accepta un `INTEGER` de longitud zero (comprovat amb el mateix mbedTLS 3.5.0), que és el lector perdonador que va deixar
  passar el certificat dolent; un lector estricte —el del navegador, i `cryptography` de Python— el refusa.
- **La petjada és sempre la del DER**, que és el número que dona `openssl x509 -fingerprint -sha256`: la del primer arrencada i
  la del segon són el mateix número (calcular-la sobre el text PEM donava dos números diferents per al mateix certificat).
- **Per què no és compartit**: un certificat igual per a tots els aparells és una clau privada que tothom té, i el que això ha de
  protegir —que la foto d'una casa no viatgi en clar— no ho protegiria gens.
- **Autosignat vol dir que el navegador en dubta**, i és normal: **la petjada SHA-256** surt pel consola i es compara la primera
  vegada (`curl --insecure` o fixant-la). El que autentica de debò és la clau de la URL. Amb el certificat ben escrit, Firefox sí
  que dona **`Advanced → Accept the Risk and Continue`**; per deixar-lo fixat de debò: `Settings → Privacy & Security →
  Certificates → View Certificates → Servers → Add Exception`.
- **El 80 només contesta `301`** cap a `https://<el que hagis demanat>`, sense cos i sense clau: un `http://` que no diu res sembla
  un aparell mort. No hi ha cap altra cosa en clar.
- **I aquesta placa encén la càmera tota sola** (1.1.8): `camera_on_demand` és la seva **app d'inici**
  (`-DLUNOK_HOME_APP`), o sigui que una placa endollada en un racó ja anuncia i ja serveix sense que ningú escrigui res al
  prompt. `cfg home` la pot canviar i `cfg home none` deixa el prompt sol (docs/30).

## 6. El sensor

**El rellotge del sensor són 10 MHz**, i és el número del fabricant: `TimerCam-idf`, branca `FishEye`,
`timer_cam_config.h` → `#define CAM_XCLK_FREQ 10000000`. S'hi havien posat 20 de memòria, i un sensor d'aquesta família
**sense el seu rellotge no contesta la SCCB** — i el que falla llavors no és la foto, és la detecció del sensor.

**Les mides es mapen pel nom, mai amb un `cast`**: `CameraSize` (sis noms nostres) i `framesize_t` (catorze valors del driver,
que comença a 96x96) són dues llistes diferents. Convertir-les amb un `cast` donava `kSvga` → `FRAMESIZE_HQVGA` (240x176) i
`kUxga` → `FRAMESIZE_QVGA` (320x240): la foto sortia d'una altra mida de la que deia `/status/`. El mapa és un `switch` a
`the_sensor_size()`.

**El sensor s'obre amb el heap sencer, i el DMA del driver cap als 8 KB** (1.1.6). Tres coses que es van aprendre a la placa
amb un `E_CAMERA` que no deia res:

- **El sensor s'obre amb el heap sencer**, i això és el que va fer que s'obrís de debò: `esp32-camera` reserva els coixins dels
  fotogrames a la PSRAM i un coixí de DMA a la RAM interna **d'una tirada**, i si el TLS i el WiFi ja han deixat el heap a
  trossos la reserva falla i `esp_camera_init` torna **`ESP_FAIL`** — un error de memòria que sembla del sensor.
- **Els coixins del WiFi i del LWIP van a la PSRAM** (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`), com a la resta de bandes
  d'aquest projecte: la RAM interna queda per al que ha de ser intern, que és el DMA del sensor.
- **L'app obre el sensor abans del servidor**, amb el heap sencer, que és el que fa el fabricant a la seva pròpia firmware
  (obre la càmera abans de la wifi). Si no s'obre, ho diu i el servei segueix: `/status/` respon i la foto ho torna a provar.

**`cam_hal: EV-EOF-OVF` no és cap error del sistema** (mesurat a la placa, 8/12). És el driver d'`esp32-camera` dient que **ha
perdut un fotograma**: la interrupció del sensor volia posar la fi del fotograma a la cua d'esdeveniments de la seva tasca
(`xQueueSendFromISR`), la cua era plena —són set llocs— i el driver **atura el DMA i llença aquell fotograma**
(`ll_cam_send_event`, `cam_hal.c`). Passa quan el sensor va més de pressa que la tasca, que ha de copiar cada tros del coixí DMA
de la RAM interna cap al coixí del fotograma a la PSRAM mentre la wifi i el TLS es mengen la memòria cau. **Surt sense el prefix
`[I][…]` perquè `ESP_CAMERA_ETS_PRINTF` és `ets_printf`**: escriu a la UART des de la interrupció i es salta el registre del
sistema. El fotograma següent és bo; si en surt un de cada dos, el que cal tocar és la mida, els coixins (`fb_count`) o el mode
de captura (`CAMERA_GRAB_WHEN_EMPTY` fa esperar el sensor en lloc d'escriure a sobre).

**I des de l'1.1.10 el sensor encallat es torna a obrir sol**: si `esp_camera_fb_get` torna NULL —el que passa després d'un
desbordament, quan els coixins es queden marcats com a ocupats— el nucli **tanca i torna a obrir el sensor** i demana el fotograma
una altra vegada, en lloc d'esperar un desencallament que pot no arribar mai (que era una càmera que deixava de fer fotos fins al
reinici). També són **tres coixins** i no dos, que és un fotograma més d'aire mentre s'envia el que s'ha fet. I quan tot i així no
n'hi ha, la resposta és **`503 E_NOFRAME`** amb el que el HAL ha vist; el `409 E_BUSY` queda només per a una segona petició de
debò, que és el que diu. La pàgina del navegador, a més, **torna a demanar la foto un cop** si la imatge no carrega.

**I quan el sensor no s'obre, el consola diu què ha passat** — són tres averies diferents i abans es deien igual:

```
[I][CAM] opening the sensor at 800x600: 4032 kB of PSRAM free of 4096, 96 kB of RAM
[W][CAM] the sensor did not open: 0x105 (ESP_ERR_NOT_FOUND)
```

| codi | què vol dir |
| --- | --- |
| `0x105` `ESP_ERR_NOT_FOUND` | l'SCCB no ha contestat ningú: pins, alimentació, o el rellotge del sensor |
| `0x106` `ESP_ERR_NOT_SUPPORTED` | hi ha bus i algú contesta, però cap sensor que el driver conegui |
| `0x101` `ESP_ERR_NO_MEM` | no hi ha hagut lloc per als coixins (la PSRAM) |
| `0xffffffff` `ESP_FAIL` | una reserva del driver ha fallat, gairebé sempre la de la PSRAM |

I la línia d'abans dona la memòria lliure, que és el que distingeix l'última fila de les altres.

**I des de l'1.1.5 el `500` de `/take_picture/` ho porta escrit**, perquè qui ho llegeix des del navegador no té el consola al
costat:

```json
{"error":"E_CAMERA","message":"the sensor did not open: 0x105 ESP_ERR_NOT_FOUND, sccb: nobody answers on sda 25 / scl 23"}
```

El que hi ha darrere la coma és el que el HAL ha après **preguntant-li al bus ell mateix** després de la fallada: encén el
rellotge del sensor (LEDC timer 0, canal 0, els mateixos que el driver), posa el reset alt, obre la SCCB al port 1 i passa per
totes les adreces. Cada aparell que contesta hi surt amb el seu **PID** (`0x3c pid 3660` és una OV3660, `0x26xx` una OV2640):

| el que diu | què és |
| --- | --- |
| `sccb: nobody answers on sda 25 / scl 23` | no hi ha ningú al bus: alimentació, cable o rellotge |
| `sccb: 0x3c pid 3660` | el sensor hi és i és el que toca: el que falla és una altra cosa (memòria, driver) |
| `sccb: 0x3c pid 26xx` | hi ha un sensor, però no és el d'aquesta placa |
| `sccb: the bus could not be opened` | el port I2C no s'ha pogut obrir |

- **OV3660** (2048×1536, JPEG al xip), darrere el driver oficial `espressif/esp32-camera` (component del registre, docs/80). Els
  setze pins del DVP són del PinMap del fabricant i viuen a `lib/hal_timercam` (docs/50).
- **Fuente els buffers a la PSRAM** (2 fotogrames): a SVGA i qualitat 12 un JPEG són ~60–90 KB.
- **S'adorm sol** al cap de **seixanta segons** sense que ningú el demani: la cel·la de la placa és de **270 mAh** i la càmera és
  l'única cosa que la fa baixar (docs/75). `/status/` ho diu amb `asleep` i `camera.status().idle_ms` des de Lua.
- **I quan s'adorm ho decideix la placa, no l'app**: `cfg camera idle [0|30|60|120|300]` al consola, desat a l'NVS i aplicat a
  l'arrencada i a l'instant. `0` vol dir **mai** (el sensor es queda ences), i els altres són segons de quietud. El compte es
  reinicia amb cada foto, cada `begin` i cada comandament, o sigui que mentre li demanis alguna cosa cada menys d'aquest temps el
  sensor no es tanca.
- **El flaix és el LED de la placa** (GPIO2), i el seu ús no és el d'il·luminar una habitació: encendre'l fa baixar la tensió i és
  el que el fabricant mateix avisa que pot reiniciar el xip (docs/50, docs/95).

## 7. Com un altre lunokOS la troba i la captura

L'anunci és **mDNS**, el protocol que fa que un nom `.local` existeixi sense servidor de noms.

| Camp | Valor |
|---|---|
| Host | `lunokOS-A1B2.local` (el nom de la placa, en minúscules) |
| Servei | `_lunokcam._tcp` |
| Port | 443 |
| TXT | `kind=camera`, `name=<nom>`, `board=m5-timer-camera-f`, `ver=1.1.7`, `tls=1`, `path=/take_picture/`, `shot=svga`, `cert=<la petjada SHA-256 del certificat>` |

**La clau no hi és i no hi serà.** La **petjada del certificat sí**: és un número públic i és el que permet a una persona
comparar el que surt pel consola de la càmera amb el que ella anuncia.

El camí sencer, que és el que fa l'app `cameras` (docs/40), és **una sola crida**:

```lua
local cameras = mdns.find('_lunokcam', '_tcp', 1500)   -- {{name, host, port, address, txt}, …}
local one = cameras[1]
local route = nil -- `path` del TXT, que sempre és /take_picture/
local r = http.download('https://' .. one.address .. ':' .. one.port .. '/take_picture/?key=' .. key,
                        '/data/cameras/foto.jpg', { ms = 30000, insecure = true }):await()
```

**Per què `insecure`** (1.2.5): el certificat de la càmera el fabrica ella mateixa al primer arrencada, o sigui que **cap client
no en pot comprovar l'origen** —no hi ha autoritat que l'avali i el client no en té el PEM abans de parlar-hi—. El que es fa és
xifrar la connexió amb el certificat que la càmera dona: **la clau de la URL i la foto no viatgen en clar**, i el que no es pot
afirmar és que el servidor sigui qui diu ser. Fixar-lo de debò demanaria tenir el PEM abans de la primera connexió, i les dues
maneres de tenir-lo —una porta en clar a la càmera o acceptar-lo a cegues— són pitjors que el xifrat sol. La placa que rep la foto
ho té permès amb `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`, que **només val per a les connexions sense CA** (docs/30).

**`insecure` és de la petició i no del sistema** (1.2.6): viatja dins la feina (`kernel::net::Request::insecure`) i mor amb
ella, o sigui que **la foto de la càmera és l'única cosa que es baixa sense comprovar el certificat**. Una pàgina qualsevol que
l'app demani després —el temps, una botiga, el que sigui— torna a exigir un certificat de debò, perquè no hi ha cap global que
algú pugui deixar encès.


## 8. El que encara no hi és

- **El punt d'accés.** L'amo: *«farem l'ap també.... pero no ara»*. Avui la placa és **només estació**: entra a la xarxa de casa.
  El dia que es faci, les portes seran `ap_start/ap_stop/ap_ip/ap_clients` a `INet` i el mode `WIFI_MODE_APSTA` que la provisió ja
  fa servir (docs/50).
- **Desar les fotos al disc** (`?save=1`): el disc de la placa és d'1,4 MB i una foto de seixanta kilobytes hi cap, però no és
  l'objectiu d'aquesta versió.
- **Bluetooth**: aquesta placa no n'afegeix cap suport. El nom surt de l'eFuse i prou.
- **Streaming de més de deu fotogrames per segon**: amb WiFi i la PSRAM, l'ESP32 dona el que dona; el sostre és la mesura, no el codi.

## 9. El parany que va fer que tot fos un 404 (1.1.3)

- **`esp_http_server` no entén de comodins si no se li diu**: amb el `uri_match_fn` que posa `HTTPD_DEFAULT_CONFIG()` —o sigui
  `NULL`— l'emparellador és `httpd_uri_match_simple`, que és **una comparació de text exacta**. La ruta única `/*` que aquest
  servidor registra només hauria casat amb una petició que fos literalment `/*`, i tota la resta —`/status/`, `/take_picture/`,
  `/`— queia al 404 de dins d'IDF: `404 Not Found` amb el cos `Nothing matches the given URI`, **vingués el mètode que vingués**
  (un `PUT` també dona 404, no 405, perquè ni tan sols arriba a mirar el mètode). Es diu amb
  `config.httpd.uri_match_fn = httpd_uri_match_wildcard`, i és el que fa l'1.1.3.
- **Per què no es va veure abans**: a l'emulador el servidor és el nostre (`emu_web.cpp`), amb el seu propi encaminador; el
  d'IDF només existeix a la placa. És el primer camí que el PC no podia ensenyar.
- **I el registre no s'ignora**: si `httpd_register_uri_handler` falla, surt `[W][WEB] the page route was not taken: <error>`
  pel consola. Un servidor que contesta 404 a tot s'ha de veure al log, no deduir-se des del navegador.

## 10. Com es prova

**A l'emulador** (cap placa, cap xarxa de debò: un socket a `127.0.0.1`, `docs/85`):

```sh
pio run -e emulator
Xvfb :97 -screen 0 1280x1024x24 &            # mai la pantalla de l'amo
DISPLAY=:97 .pio/build/emulator/program --board m5-timer-camera-f --no-gui \
    --web-port 8099 --state /tmp/cam --fs /tmp/cam --script prep.script   # cfg wifi on ; wifi add casa secret
DISPLAY=:97 .pio/build/emulator/program --board m5-timer-camera-f --no-gui \
    --web-port 8099 --state /tmp/cam --fs /tmp/cam --run camera_on_demand
curl "http://127.0.0.1:8099/status/?key=$KEY"
curl "http://127.0.0.1:8099/take_picture/?key=$KEY" -o shot.jpg     # FFD8 = JPEG
curl "http://127.0.0.1:8099/stream/?key=$KEY&seconds=2&fps=2" -o s.mjpeg
```

L'emulador dona un JPEG de debò (64×48, un degradat que és d'aquest projecte) i **no fa TLS**: el xifrat només es valida a la
placa, amb `curl --insecure` o `openssl s_client -connect nom.local:443`.

**A la placa**: es grava, s'obre el consola i es llegeix la clau; després, des d'un altre PC de la mateixa xarxa, la URL que ha
sortit. La petjada es compara la primera vegada.

**Els quatre casos escrits** (a `test/test_apps/test_main.cpp`, compilats i **no llançats**: la suite es llança quan l'amo ho
diu):

| Test | Què fixa |
|---|---|
| `test_the_camera_board_has_a_camera_and_an_atom_has_not` | la placa de la càmera té `camera`/`web`/`mdns` i el sensor `OV3660`; a l'ATOM la mateixa app no arrenca i diu `needs camera and this board has not got it` |
| `test_a_key_of_thirty_two_bytes_is_forty_three_characters_of_url` | `crypto.b64` de 32 bytes fa **43** caràcters de l'alfabet d'URL i `crypto.unb64` els desfà sense pèrdua |
| `test_the_announcement_says_camera_and_never_the_key` | `mdns.service('_lunokcam', …)` amb `kind=camera` sí; amb `key=` **no** |
| `test_the_web_server_opens_says_where_and_closes` | `web.status()` abans i després, `web.start` amb la clau de l'app (43 caràcters), `web.poll()` sense res aparcat, i `web.stop()` |

**I el port que el servidor diu és el que escolta** (1.1.25): `web.status().port` era el número que l'app havia demanat, i a
l'emulador això era una mentida —la placa escolta el 443 que li demanen, i l'emulador el port de les seves opcions, perquè un port
privilegiat del host no és seu—. El nucli pregunta ara el HAL (`web_port()`) quan el servidor ha arrencat. El cas demana **el seu
propi port** (`web_port = 8791`) i no el 8080 de la casa: una màquina amb alguna cosa al 8080 —una còpia, un proxy, un sincronitzador—
feia fallar el `bind` i el cas sortia vermell amb el codi bé (mesurat a màquina de l'amo, 9/12: el syncthing té el 127.0.0.1:8080).

La petició de debò (clau bona → JPEG, clau dolenta → 401) és la recepta de `curl` de dalt: dins d'un test no es pot esperar una
connexió sense aturar el torn del nucli que l'ha de contestar.
