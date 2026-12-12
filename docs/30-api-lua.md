# 30 · API de Lua

Aquest és el contracte entre una app i el sistema. Tot el que no hi és, no existeix.

## Com es llegeix

- **Síncrona** vol dir que torna de seguida i no espera res.
- **⏳ asíncrona** vol dir que **retorna una promesa** i que el nucli no s'atura mentre la cosa
  passa. El resultat s'agafa amb `:await()` o amb `:then(...)`.
- **Error immediat**: la funció llança una taula `{code, message}`. **Error asíncron**: la promesa
  es rebutja amb la mateixa taula.
- Els mòduls són **globals plans** (`sys`, `time`, `alarm`…). No hi ha cap taula `lunok.` que els
  envolti: ocupa més memòria i no aporta res.

### `require(name)`: una app en més d'un fitxer (0.148.0)

`require('shelf')` llegeix **`shelf.lua` de la carpeta on es va instal·lar l'app** i el corre **una vegada**;
el valor que torna és el mateix a cada `require` següent amb aquell nom, i un mòdul que no torna res val
`true`. El que queda carregat és a **`package.loaded`**, que és l'única cosa que té la taula `package` —
**no hi ha `package.path`, ni `cpath`, ni searchers, ni preload**—.

- **El nom**: `require('pages/chapter')` és `pages/chapter.lua`, dins de la mateixa app. No pot pujar
  (`..`), no pot començar per `/` i **no porta punts**; el nucli és qui ho comprova, perquè és qui sap on és
  l'app (docs/70).
- **El mòdul no és cap porta al disc**: només arriba a la carpeta d'aquella app, i `load`, `loadfile` i
  `dofile` segueixen sent `nil` (docs/20).
- **El motiu és la mida**: cada mòdul és un chunk amb el seu sostre de codi i els seus 200 locals, o sigui
  que una app de mil cinc-centes línies pot créixer (docs/46, D6).
- **Errors**: un nom que no és cap fitxer, un nom que surt de l'app i un mòdul que peta són un **error de
  Lua** (es poden agafar amb `pcall`); el d'un mòdul que peta diu el nom del fitxer i la línia
  (`part.lua:1: boom`).

```lua
local shelf = require('shelf')     -- llegeix shelf.lua i el desa a package.loaded.shelf
local again = require('shelf')     -- el mateix valor, sense tornar a llegir res
assert(shelf == again)
```

## Què hi ha avui (30/10)

El contracte d'aquest document és el sencer; el codi encara no. Ja hi són:

- `print(...)`, `console.print(...)` i `console.write(s)`.
- `sys.version`, `sys.board`, `sys.emulator`, `sys.lua` (valors, sense cridar res) i **`sys.name()`**, que és una
  crida des de la 1.1.0 (el nom de la placa).
- `sys.heap()`, `sys.gc(mode)`, `sys.time_ms()`, `sys.turn()`, **`sys.idle_ms()`** (la inactivitat de la persona, la mateixa
  que fa dormir la placa), **`sys.delay(ms)`** i **`sys.caps()`**, i des de la
  0.189.108 **`sys.stats([<paraula>])`**, els comptadors que `stats` imprimeix.
- **`console.read_line()`** i, amb ella, **el teclat de l'app**: mentre una app viu, tot el que s'escriu va a ella i no a la shell.
- **`term`**: només `width` i `height`, la mida d'una pàgina de text. **Cap codi d'escapament** —els sis que hi havia (`clear`,
  `reset`, `color`, `move` i els dos del cursor) van marxar a la 0.190.187, i amb ells les constants de color— (vegeu la secció `term`
  més avall): el que una app vol dir al terminal ho diu amb `console.print` i espais.
- **`Promise`**: `p:await()`, `p:and_then(ok[, err])`, `p:catch(err)`, `p:finally(fn)`,
  `p:timeout(ms)`, `p.state`, i `Promise.resolve/reject/is`. Errors `E_NOTASK`, `E_TIMEOUT`,
  `E_INVAL` i `E_BUSY` amb taula `{code, message}`.
- **`net`** (connectar, escanejar, afegir, esborrar, provisioning i `ntp`), **`http.get`** (una
  pàgina amb TLS), **`fs`**, **`qr`**, **`json`**, **`time`**, **`alarm`**, **`term`**, **`app`**,
  **`power`** (les dues menes de son, la velocitat del processador i la bateria), **`led`** (el llum),
  **`imu`** (el sensor del Matrix) i **`button`** (el botó, i el hook `on_button`).
- **`cfg`** (0.189.106): els ajustos del sistema que una app pot **escriure**, amb la mateixa porta que la
  comanda `cfg` del prompt —teclat, imatge de l'arrencada, app de l'inici, l'ordre per usos, les instruccions d'un torn,
  el parpelleig del cursor, més les dues llistes que un desplegable necessita. **I el disc preferit és també el terra de
  `/data`** (0.190.8): una app no necessita cap porta nova per saber-ho — `fs.mounts()` li diu el `type` de la fila.
- **`admin`** (0.189.99): el paquet d'una app que el manifest permet amb `admin` als seus `permissions`.
- **`crypto`** (0.190.258): `random`, `key`, `seal` i `open`, que és el que una app necessita per desar un secret i res més
  (vegeu la secció, i `docs/45` per a l'app que la va fer néixer).
- **`a2dp`** (0.200.75): l'altaveu de l'altra banda de l'aire, amb la cerca, l'enllaç i el to. **És l'única taula d'aquest
  document que només existeix en una banda** —l'ATOM Lite amb Bluedroid—, o sigui que una app ha de preguntar `a2dp == nil`
  abans de fer-ne res (vegeu la secció).

**I des de la 1.0.0 aquesta llista és el que la màquina té, no el que podria tenir**: el manifest de l'app diu a
`permissions` quines taules vol i la VM es fa amb aquelles i cap més —una taula que no es demana és un `nil`, i `if a2dp ~= nil`
és la pregunta que una pàgina pot fer—. Sense cap nom al manifest no hi ha cap taula. **`admin` no és una clau a part**: és un
permís més de la llista. El perquè (memòria: 27 206 B de taules
per a tothom, 14 461 B de biblioteca de Lua al darrere) i el detall de què passa quan una taula no existeix en aquesta banda
són a docs/40; la llista de noms que es poden demanar és la de les taules d'aquest document.

**Encara no hi és**, i una app que ho cridi peta amb «attempt to call a nil value»:
`console.flush()`, `console.read()`, `console.on_data()`, `time.format`/`parse`/`sync`,
`Promise.all`/`race`, `app.spawn`/`raise`/`save`/`restore`, `net.softap`, `power.off`, i els mòduls
`store` i `log`. (`console.read_byte`, `time.utc` i `time.tz` hi són des de la 0.125.0 i ja no són en
aquesta llista; `time.local` no hi serà mai, perquè `local` és una paraula de Lua i la crida es diu
`time.date`.) Les taules d'aquest document ho marquen amb
⏳, i el que queda fitat és a `docs/90`.

`term.width()` i `term.height()` tornen **80 i 24**, que és el valor per defecte del contracte: el
fitxer `cfg/console.json` encara no es llegeix.

## Errors

| Codi | Quan |
|---|---|
| `E_UNSUPPORTED` | La placa no té la capacitat que demana la crida |
| `E_NOENT` | El camí o la clau no existeix |
| `E_EXIST` | **Reservat**: cap crida el torna avui (el que hi ha és `E_NOENT` quan falta i el refús de política de `docs/70` quan no toca) |
| `E_NO_HANDLES` | El pool de fitxers oberts és ple |
| `E_INVAL` | Paràmetre dolent |
| `E_TIMEOUT` | Ha trigat més del que s'havia dit |
| `E_IO` | Error del disc o del port |
| `E_NOMEM` | S'ha exhaurit el pressupost de memòria de l'app |
| `E_PERM` | El manifest no declara el permís. **El primer que el fa servir és la pantalla bloquejada** (0.189.99): un `ui.full_screen(false)` mentre una app d'administrador té el pany posat el torna amb aquest codi i el motiu escrit (vegeu `admin`). **I des de la 1.0.18 també el torna qui vol girar un killswitch sense ser administrador**: `cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` i `gps.off()` són les claus del panell, i una pàgina que no porta `admin` al manifest només les llegeix (docs/30, docs/50) |
| `E_TOOBIG` | El resultat no cap al sostre permes |
| `E_NOSPC` | No queda lloc: el disc o la memòria per a la resposta |
| `E_UNAVAIL` | El que es demana no hi és en aquesta placa ara (per exemple, una targeta que no s'ha muntat) |
| `E_TLS` | El certificat del servidor no és acceptat, o la connexió xifrada no s'ha pogut fer |
| `E_HTTP` | El servidor no hi era, o ha plegat abans d'acabar de respondre |
| `E_INSTALL` | **Una cadena d'instal·lació no ha arribat al final** (0.200.9): el llistat no ha vingut, un fitxer ha fallat, l'app ha vingut sense `manifest.json` o el nom no s'ha pogut prendre. La porta és `admin.install` i el motiu ve escrit a `message`, que és el mateix que diria `repo install` (docs/41) |
| `E_NONET` | La placa no és en cap xarxa: la ràdio no ha pujat, o s'ha perdut |
| `E_BUSY` | Ja hi ha una operació en curs en aquest recurs, o el **llum és ocupat** amb un moment del sistema (docs/30) |
| *(les paraules del maquinari)* | Des de la 0.118.10, quan el que ha refusat és un driver i el driver ho sap, **el codi no és `E_BUSY` sinó la seva frase sencera**, amb el nom de l'error del framework i la memòria lliure: `the radio did not come up (ESP_ERR_NO_MEM; 4 120 B free, largest 1 536 B)`. `E_BUSY` queda per al cas de debò —una ràdio ocupada amb una altra feina—, i la resta es poden distingir sense un flaix més (docs/50) |
| `E_NOTASK` | S'ha cridat `await` fora d'una tasca |
| `E_NOTFOREGROUND` | **Reservat**: cap crida el torna avui. Dins d'una finestra d'alarma el que passa és que `console.is_foreground()` diu `false` i el que s'escriu a la consola queda al log (docs/60) |
| `E_BUDGET` | **Reservat**: el pressupost per torn ja existeix i fa cedir l'app (0.90.0), però el matar amb aquest codi després de dos avisos encara no (docs/20, docs/75) |

## Capacitats

`sys.caps()` torna una taula plana. Cada clau és `true` o `false`:

`console`, `display`, `input`, `led`, `imu`, `env`, `littlefs`, `sd`, `nvs`, `rtc`, `rtc_wake`,
`net_wifi`, `net_http`, `net_prov`, `battery`, `sleep_light`, `sleep_deep`, i des de la 0.192.63 les dues
ràdios que hi faltaven: `lora` i `gps`.

`rtc` és el **domini RTC del xip** —el temporitzador i la memòria que sobreviu al son profund—, no un
rellotge amb pila: dona l'hora mentre hi ha corrent i **la perd en desconnectar**. `input` i `led` són
de la placa, i per això cap xip els té per si sol.

La regla de la llista, perquè no s'hi busqui el que no hi ha:

- **Una entrada és una pregunta que l'app fa abans de triar camí**, i la resposta és el que li diu si
  ha de fer una cosa o una altra. Quan la resposta és que no, la crida no falla d'una manera estranya:
  dona `E_UNSUPPORTED`.
- **I el que el manifest ja diu no es pregunta** (1.0.19, l'amo: *«ja que el manifest dona la llista de capacitats, no cal
  que les apps reguntin si hi ha vidre o no, oi?»*): una pàgina que **no pot fer res** sense el vidre, el tàctil, el sensor,
  la ràdio o el cel ho diu a `needs` del manifest i el sistema la refusa abans de fer cap VM —amb la peça que falta a la
  frase—, o sigui que dins seu no hi ha cap `if not caps.display then … return`. Les quaranta guardes que hi havia s'han tret
  (docs/40). El que **sí** que es pregunta és el que l'app aprofita si hi és —una fila de més a Settings, un receptor
  opcional al mapa—, i allò es diu `optional` al manifest i es mira amb `sys.caps()` (docs/40).
- **Hi ha interfícies i hi ha propietats d'una interfície.** `console`, `display`, `input`, `led`,
  `imu`, `env`, `littlefs`, `sd`, `nvs`, `rtc` i `net_wifi` són interfícies (una peça que pot ser
  `nullptr`); `rtc_wake`, `sleep_light`, `sleep_deep` i `battery` són propietats de les del rellotge i
  de l'energia, i `net_http` i `net_prov` de la de xarxa. **Totes són maquinari o una manera de
  parlar-ne**: `ansi` va marxar amb els codis d'escapament (0.190.187).
- **Els números i les formes no són capacitats, són dades**: quantes tecles hi ha i de quina mena és
  `button.list()`; quants llums, `led.count()`; quants bytes queden, `fs.space()` i `sys.heap()`. Una
  capacitat que digués «tres tecles» seria una segona veritat que es pot desdir de la primera.
- **Per tant, les tecles hi són sota `input`** (una tecla o un dial de tres dona el mateix `input:
  yes`) i la **memòria del RTC hi és sota `rtc`**, amb el fitxer que la fa servir a `mounts` (`/rtc`,
  7 168 B). **La FRAM és l'única peça que no hi és**: només es veu com a `/fram` a `mounts`, mentre
  que `/sd`, `/nvs` i `/rtc` tenen bit **i** muntatge. És una decisió oberta a `docs/90`.

Als ATOM d'avui `caps` respon **13 de 19**, el Matrix **14 de 19** perquè hi afegeix `imu`, el Paper
**15 de 19** amb el SHT30 contestant, el vidre i el GT911, i sense bateria ni targeta —**16** amb la
bateria llegida **o** la targeta, **17** amb totes dues, que és el sostre d'aquesta placa: les deu del
xip, `littlefs`, `sd`, `input`, `battery`, `env`, `touch` i `display`— i l'emulador **el que diu el
model que imita**: 13 al model de l'ATOM (12 si el terminal no és ANSI), 14 al del Matrix i **17** al
del Paper (16 sense ANSI), que ja porta la targeta `emulator/sd`, el vidre, el GT911 i la bateria que el
emulador es presta sol, i els treu amb `--no-display` / `--no-touch` (docs/50, docs/85). Els números del
Paper **no són una previsió**: l'1/11 la placa va dir **15 de 18** amb la 0.10.1 (bateria i targeta
dins) i una lectura de l'aire hi va donar `air 21.1 C 63.5 %` (docs/95, E-5).

---

## `sys`

`sys` és una taula plana: el que és un valor es llegeix sense cridar res, i el que fa feina és una
funció.

| Nom | Torna | Notes |
|---|---|---|
| `sys.name()` | cadena | **El nom d'aquesta placa** (1.1.0): `lunokOS-A1B2`, dels dos darrers bytes de l'eFuse, el mateix que fa servir el teclat de Bluetooth i sense Bluetooth pel mig. **Fins a la 1.0.19 era un valor i no una funció** —la cadena `"lunokOS"`—, o sigui que una app que el llegeixi sense cridar-lo concatena una funció i peta; el canvi és de la 1.1.0 i el que llegeix el nom per anunciar-se (la càmera, `mdns.start`) el crida (docs/47, docs/50) |
| `sys.version` | cadena | La versió del sistema, la mateixa que respon `version` |
| `sys.board` | cadena | El nom de la placa **tal com surt a `board =` de `platformio.ini`** (`m5stack-atom`), o el nom propi de la placa de la família que canvia què es pot tocar (`m5stack-atom-matrix`). Al PC és el model que l'emulador ha rebut a `--board` (docs/85) |
| `sys.emulator` | booleà | Cert només al PC: diu que la placa de `sys.board` és de mentida |
| `sys.lua` | cadena | La versió de Lua que porta el sistema |
| `sys.caps()` | taula de capacitats | Vegeu a dalt |
| `sys.heap()` | `{free, used, limit, peak, extra_total, extra_free, extra_chip, ram_free, ram_largest, ram_total, ram_used, ram_booked, ram_blocks, extra_booked, books_lost, himem_total, himem_free, himem_window, stack_bytes, stack_free, stack_tasks}` | Bytes del pressupost de l'app i, al darrere, la **memòria extra** de la placa (la PSRAM del Paper): `extra_total` és el que la CPU **pot adreçar** (4 MB, no els 8 del full de dades) i `extra_free` el que en queda; tots dos són **zero** en una placa que no en té, que és la veritat i no un error. **`ram_free` i `ram_largest` són la RAM de la placa** (l'altra casa, la que necessiten els drivers i el sistema de fitxers) i no la suma amb la PSRAM: és el número que va explicar un `ENOMEM` de `fopen` amb 1,7 MB de PSRAM lliures, i el terra `pal::kHomeReserveBytes` és el que el manté (0.151.20, docs/75). **`ram_total` és el que el heap d'aquella casa pot donar i `ram_used` el que hi ha pres** (el total menys el lliure): és contra aquest total que es llegeix `ram_free`, i sense ell una pàgina comparava 170 KB amb els 8 MB de la PSRAM. `ram_booked` són els bytes d'aquella casa que els llibres de la memòria saben de qui són i `ram_blocks` quants blocs hi ha escrits; `books_lost` diu quantes peticions no hi van cabre, o sigui quant del que està pres no té nom (0.192.92, docs/75). **I des de la 0.200.68 hi ha la meitat de la placa que no és un heap**: `extra_chip` és la mida del xip de PSRAM (vuit megabytes on `extra_total` en diu quatre), `himem_total` i `himem_free` són el **banc de darrere del commutador** —memòria que el CPU només veu per una finestra i per tant no té cap punter per donar— i `himem_window` són les pàgines que el commutador mateix necessita, que són un forat i no memòria de ningú. `stack_bytes` és el que costen les piles de les tasques (bloc de control inclòs), `stack_free` el que mai no s'ha tocat i `stack_tasks` quantes n'hi ha (zero en una banda que no en sap fer la llista, com l'emulador). És el que pinta el **mapa vertical de la RAM** de l'Stats (docs/45, docs/75) |
| `sys.gc("step")` | — | Fa un pas de col·lector |
| `sys.gc("full")` | — | Col·lecció completa (cara; no es fa servir enmig d'un dibuix) |
| `sys.gc("count")` | enter | KB en ús |
| `sys.delay(ms)` ⏳ | promesa | Espera sense tocar la cua d'alarmes ni el port sèrie |
| `sys.time_ms()` | enter | Rellotge monòton en mil·lisegons. **Mai salta enrere** |
| `sys.idle_ms()` | enter o `nil, error` | **El comptador d'inactivitat de la persona** (0.190.9, l'amo: *«el sistema exposa aquest valor a les apps lua que el vulguin saber. es el comptador d'idle del usuari»*): els mil·lisegons des de l'última cosa que va fer una mà a la placa —un byte de consola, un dit al vidre o una tecla del dial—. És **el mateix comptador** que fa saltar el son profund i el pany de la pantalla: n'hi ha un i no tres, i una app que s'atansi, que pari un joc o que digui «fa una hora que llegeixes» el pregunta aquí en lloc de comptar-lo pel seu compte (docs/30, docs/60) |
| `sys.turn()` | enter | **Quantes instruccions val un torn de l'app** (0.174.7): el pressupost que el comptador de l'intèrpret compara, que és un ajust de la placa —`cfg turn <n>`— i no una constant. Una app que raoni sobre torns (`luaperf` en mesura el preu) el pregunta aquí i no se'n copia el número, perquè qui el canvia és una persona al prompt (docs/20, docs/75) |
| `sys.session(key, bytes)` | **un objecte** o `nil, error` | **Una memòria de sessió, que el nucli guarda per a aquesta app sota aquesta clau** (0.179.0): la demana una vegada i la troba cada cop que l'app torna a arrencar. **I des de la 0.189.8 tampoc no es perd en apagar la placa**: el bloc s'escriu a **`/session/<id>/<key>`** (la targeta, o el flaix si no n'hi ha) quan l'app s'acaba —el bloc es queda a la memòria i només se'l queda l'allocator quan falta— i la petició que ve després d'un arrencada el llegeix del disc: `[I][MEMORY] home_eink asks for 'apps': 32768 B, restored 32768 B from the disk`. **Amb una excepció, la clau `state`**: el nucli l'esborra a cada arrencada (0.189.167, § la sessió `state`), o sigui que el que una app torna a trobar després d'un reinici és la seva caché (`apps`, `index`…) i no la forma de la vista. **I abans d'apagar o de reiniciar la placa s'escriuen tots els blocs que hi ha a la memòria** (`park_all`, 0.189.11), amb una línia per bloc que diu l'`id`, la `key`, els bytes, la ruta i el motiu: `lua parks 'one': 1024 B to /session/lua/one in 13 ms (the board is going off)`. **I un bloc els bytes del qual ja són al disc no s'escriu** (0.189.53): el nucli en guarda una petjada dels bytes que el disc té i un desament que la troba —i el fitxer hi és, amb la mida del bloc— no toca la flash: `home_eink does not park 'apps': the 32768 B on the disk are the ones it has (the app has ended)`. O sigui que desar la forma dues vegades seguides costa una comparació i no una escriptura, i el resum del desament diu les dues xifres (`0 session block(s) written, 3 already there`, docs/75). **`sessions` al prompt** diu què hi ha ara a la memòria **i què només és un fitxer** —`id`, `key`, bytes, `memory`/`memory+disk`/`disk only` i **la ruta del VFS**—, i **`sessions destroy [<id> [<key>]]`** esborra de la memòria i del disc (0.189.11, i amb una sola paraula des de la 0.189.17): **sense res, tot**; **amb un id, tot el d'una app**; **amb dos, aquella sessió i prou**; les claus són **de l'app i no del sistema** (`"apps"` és un bloc per al llançador i un altre per a l'app que vingui després), el bloc és **a zero** el primer cop (així una app distingeix una caché freda d'una de calenta) i pot ser més petit del que s'ha demanat: `size()` diu el que té de debò. `read(offset, n)`, `write(offset, text)` —que torna els bytes que hi han cabut—, `clear()`, `size()`, **`release()`** (0.179.3, l'app dóna el bloc abans d'acabar) i **`alive()`** (0.179.8, i és la pregunta que fa un bloc quan el sistema se l'ha pogut quedar: `true` mentre sigui el bloc que el nucli va donar, `false` des que el relleu de l'allocator l'ha donat per falta de memòria; les altres crides d'un bloc que se n'ha anat aixequen `the session memory was given back` i no llegeixen res, i una app que pregunti abans d'usar-lo i en demani un altre quan la resposta és `false` no perd la pàgina, docs/75); `nil, E_NOMEM` vol dir que no hi ha lloc i l'app segueix sense caché. **I cada moviment seu surt al registre** (0.179.3): `[I][MEMORY] home_eink asks for 'apps': 32768 B, made`, `… and it has them`, `… grown from 4096`, `[I][MEMORY] hog gives back 'hog': 4096 B` i, quan és el sistema qui el pren, `[I][MEMORY] … the memory is short` amb `[W][MEMORY] the memory is short: 2 block(s), 1081344 B given back for an ask of 1024 B` al darrere —**el sistema només hi va quan una petició ha fallat**, i el bloc que la petició està movent es queda: `[I][MEMORY] home_eink keeps 'apps': 32768 B, it is the block that asked` (0.179.6, docs/75). **I la falta de memòria té un ordre** (0.189.11): primer van al disc les cachés de les apps que **no** són al vidre i només si això no cobreix la petició la de l'app que hi és, que la torna a trobar quan la demana. **I el nombre de sessions d'una app no té sostre** (0.189.36, l'amo: *«Les apps han de poder fer totes les sesions que vulguin. fins que la ram o el disc rebenti!»*): la taula de vuit blocs del nucli va marxar i un bloc és un node de quaranta-vuit bytes que es fa quan es demana i es torna quan es torna, o sigui que l'única resposta que no és un bloc és la de la memòria (`there is no room`), i `sessions` i `mem` diuen el número que hi ha i no el que hi cabia. **I des de la 0.190.174 un bloc de 32 KB en amunt viu a la memòria que hi ha darrere el banc de commutació del xip** (l'amo: *«usa himem per les sessions»*), on no hi ha cap punter i només s'hi mapeja una finestra de 32 KB alhora: `read(offset, n)`, `write(offset, text)` i `clear()` són les mateixes crides i l'app no ho nota —el nucli hi arriba per offset, que és com aquesta API va néixer—, però **`cv:capture` i `cv:blit` porten el tros a la memòria extra, l'usen i el tornen** perquè el pintor vol un punter. `sessions` diu quants blocs són al banc (`3 of them are in the banked memory`) i n'hi cap **un de sol alhora**: el segon bloc gran es queda a la PSRAM i no falla (docs/50, docs/75) |
| `sys.session_destroy(key)` | **una taula** o `nil, error` | **Una app llença una sessió seva** (0.189.16): la del `key`, **de la memòria i del disc**, i les altres sessions de l'app no es toquen. És l'única de les tres portes que ho fa de debò: `release()` dóna el bloc **i el desa al disc**, i `clear()` posa els bytes a zero i la propera arrencada torna a llegir el fitxer. Torna `{blocks, files, bytes}` —què hi havia i què s'ha esborrat: `32768` bytes d'una caché, o zeros si no hi era, que no és cap error—, i el rellotge de generacions fa que un objecte de l'app que encara tingui el bloc respongui `alive() == false` i que les seves crides aixequin `the session memory was given back` (docs/30, docs/75). És el que fa servir una pàgina que ha d'esborrar la seva caché quan la persona ho demana, sense passar pel prompt |
| `sys.reboot([reason])` | no torna | **Reinicia la placa** (0.171.0): la imatge del moment (el dibuix `reboot` del splash) va al vidre, s'espera la tinta i la placa torna a arrencar. `reason` és el que queda al log —`[I][APPS] wipe restarts the board: the NVS was erased`—, i el que fa la feina és el mateix `reboot` del prompt (docs/50). **No torna**: la VM de l'app mor amb la placa, i per això el que calgui desar s'ha de desar abans |
| `sys.deepsleep([reason])` | no torna, o `nil, error` | **La placa s'adorm amb les tecles vives** (0.189.25): la imatge del `sleep` va al vidre, l'app es tanca amb els seus comiats, les sessions s'escriuen i el xip dorm **mantenint el corrent**, amb la **tecla del dial (GPIO38)** com a despertar. És la lluna de la targeta de la barra i el `deepsleep` del prompt, i les tres coses són el mateix camí (docs/50). **I des de la 0.190.15 és el mateix camí que la resta de baixades**: amb una alarma a la cua la placa també es desperta a l'hora dita (`the_hour_of_a_sleep`), perquè dormir no és endur-se les alarmes. **No és `power.off()`**, que talla el corrent i no arma res, ni `sys.reboot`, que torna sol: aquí torna quan una persona prem una tecla o quan arriba la propera alarma, i **l'app torna a començar** —un son profund és un reset— amb la pàgina a la tinta mentrestant. `reason` va al log amb el nom de qui ho demana. Una placa que no té cap tecla en un pin que el xip vigili **ni cap alarma a la cua** respon `nil, E_UNSUPPORTED` **sense gastar la imatge**. **I hi ha una placa on el botó de debò no pot ser la porta**: a la T5 E-Paper S3 Pro el `S3` penja de l'expansor i la seva línia (`PCA_INT`, GPIO38) no és cap GPIO de l'RTC, o sigui que **no pot** despertar un son profund; el que sí que pot és el **BOOT del xip** (GPIO0), que és el que arma el fabricant, i el dit al vidre (GPIO3) quan «Wake on touch» ho diu (0.190.108, docs/50) |
| `sys.shell()` | objecte de sessió o `nil, error` | **Una sessió del shell del sistema** (0.159.0): el mateix shell que atén el prompt, amb **tres canonades** en comptes d'un terminal. Vegeu «Una sessió del shell» més avall |
| `sys.commands()` | **una taula de paraules** | **Les comandes que respon el prompt** (0.189.9, i `55` des de la 0.190.281 amb `rotate`), les mateixes que el nucli llegeix a `help` i a la línia de text, perquè una pàgina que les llista i el prompt no es poden contradir. És el que fa servir el selector de comandes de l'app `shell`, que hi posa una fila per paraula i deixa la triada a la línia del prompt **sense enviar-la** |
| `sys.stats([<paraula>])` | **una taula de paraules** o **cinc números**, o `nil, error` | **Els comptadors del sistema, per a una pàgina** (0.189.108, l'amo: *«si pot ser agafa de les estadístiques els tempos de les apps lua, així es pot valorar quin es el numero mágic i quins valors son segurs per ambdos sistemes»*): sense arguments, **les paraules dels comptadors que aquest build té** (`kernel.loop`, `lua.run`, `lua.own`, `lua.call`, `glass.flush`, `sd.read`…), o sigui que una pàgina llista el que hi ha i no se'n copia la llista; amb una paraula, **les crides i els microsegons** d'aquell comptador (dos enters), i `nil` per a una paraula que no és cap comptador. **I des de la 0.192.36, darrere seu, la més curta, la més llarga i quan va ser l'última** (tres enters més: microsegons, microsegons i mil·lisegons des de l'últim `stats reset`), que són les tres columnes de la taula que no hi eren: un qui pren dos valors segueix igual, perquè Lua llença el que ningú no recull. **El que una pàgina vol és la mitjana i no el total**: `us / calls` és el que costa una volta del sistema, un `lua.run` entre els torns del nucli és el que hi ha de Lua a dins, i `lua.call` és el preu d'una crida d'una app al sistema (docs/30, docs/75, docs/95) |
| `sys.settings()` | **una taula de dotze camps** o `nil, error` | **Els ajustos del sistema, llegits per una app** (0.189.13): el mateix que `cfg` imprimeix al prompt, perquè una pàgina que ha d'obeir un interruptor no el pot inventar. Els camps són `unit` (la unitat on viuen les apps: `sd`, `littlefs` o buit), `keyboard`, `boot` (la imatge de l'arrencada), `home` (l'app que surt amb la placa, o buit), **`settings_app`** (l'app que obre el botó dels ajustos del panell, o buit; 0.189.109), `week` (`monday`/`sunday`), `tz` (l'offset escrit com el prompt, `+01:00`), `dst` i **`sort_by_usage`** (booleans), `turn` (les instruccions de Lua que val un torn) i **`cursor`** (el parpalleig del cursor, en mil·lisegons; 0.189.106). **És només de lectura**: qui escriu un ajust és `cfg`, i les preferències són de la persona —una app que necessiti un commutador propi el guarda a la seva sessió (docs/30, docs/75)—. Un sistema que no en sàpiga (o que no tingui el magatzem) respon `nil, E_UNSUPPORTED` o `nil, E_UNAVAIL`, i una pàgina que ho toleri es queda amb l'ordre i els valors que tenia. El primer lector és `home_eink`, que dibuixa el grid de més usada a menys quan `sort_by_usage` és cert (docs/40) |

## `sys.name()`: el nom d'aquesta placa (1.1.0)

El mateix que fa servir el teclat de Bluetooth —`lunokOS-A1B2`, dels dos darrers bytes de l'eFuse— i **sense Bluetooth pel mig**:
un build que no porta la ràdio no té taula `bt` i sí que té nom. És el que una càmera anuncia i el que es llegeix a la URL
(docs/47).

## La sessió `state`: la vista com la va deixar la persona (0.189.12)

**Tota app que té pàgina té una sessió que es diu `state`, i el que hi ha a dins és la forma de la vista i res més.** És
el que fa que una app es pugui tancar —o que una persona marxi a una sub-vista i torni mitja hora després, o que la placa
s'apagui— i que la pàgina torni **exactament com la va deixar**: el control que tenia el cercle, la pàgina d'una llista, la
pestanya triada, les caselles marcades, el que hi ha escrit a les caixes i fins on era desplaçada una caixa llarga.

**No són preferències.** Una preferència és una decisió de la persona sobre com vol l'app —el tema, la unitat, l'idioma,
l'ordre dels elements— i viu a `/cfg` o al fitxer de dades de l'app (`fs.data`), no aquí. El criteri, en una línia: **si
l'app ho pot decidir tota sola i la persona no ho trobaria a faltar, és forma; si la persona ho tria i vol que duri, és
preferència.** Un tema fosc és una preferència encara que canviï la vista; la pestanya on era és forma.

### El bloc i el format

`sys.session('state', 1024)` —**un kilobyte és de sobres**: vuitanta línies de quaranta caràcters— i un format de text amb
**una cosa per línia**, que és el que fa que es pugui llegir amb un `hexdump` i sobreviure a una versió de l'app:

| Línia | Què diu |
|---|---|
| `v1` | **la primera línia és la versió del format** (vegeu «quan la vista canvia de forma») |
| `focus=<nom>` | el control que tenia el cercle, pel **nom que l'app li dóna** i no pel seu número |
| `page=<n>` | la pàgina d'una `ui.list` o d'una `ui.icon_grid` |
| `tab=<n>` | la pestanya d'una `ui.tabs` |
| `scroll=<n>` | la primera fila visible d'una `ui.textbox_multiline` o d'una llista llarga |
| `marked=<n>` | la fila triada d'una llista, quan la tria és part de la vista |
| `check:<nom>=0\|1` | una casella |
| `text:<nom>=<text>` | el contingut d'una caixa, amb `\n` i `\\` escapats |

**I una llista de coses es desa repetint la clau** (0.189.165): la calculadora hi guarda l'historial de les operacions amb una
línia `h=<el que es va fer>` per operació —`h=2 + 3 = 5`—, de la més vella a la més nova, i la que no hi cap és la primera que
marxa. És el mateix format d'una cosa per línia, i val per a una llista que no es pot anomenar (`focus`, `page`) perquè cada
entrada és una cosa diferent i no un valor de la pàgina. **No porta els escapes de `text:`** i no els ha de portar: una línia
de la calculadora només pot tenir xifres, els quatre signes, un punt, un espai, un `=` i l'`e` d'un exponent.

**El codi que desa i recupera és el mateix a totes les apps** i es copia sencer: no és una cosa que cada app pugui
inventar-se, perquè una app que ho fa a la seva manera és una app on el format canvia sense que ningú ho vegi.

**I el nom del document que l'app té obert no és forma** (0.192.56, l'amo: *«Paint ha de recordar l'imatge que està pintant
amb session status»*): el `state` s'esborra a cada arrencada de debò, o sigui que una pàgina que hi llegís el camí del seu
document tornaria sempre al que té per defecte —el Paint desava el dibuix al seu fitxer i en tornar obria l'esborrany d'un
altre dibuix, que és el que es va veure—. El que es vol recordar d'un document va en **una sessió pròpia**, amb la seva
clau i els seus bytes (`sys.session('status', 256)` i el camí a dins), que és el que el nucli desa a la targeta abans
d'apagar i torna a llegir quan l'app arrenca. **I el que és un esborrany no s'hi desa com si fos un nom**: `''` vol dir que
la persona encara no l'ha batejat, i és el que fa que el `Save` de després torni a preguntar on va.

**Un pas enrere també és una sessió i no una pila** (0.192.56): el Paint desa **una captura del paper** abans de pintar un
traç en un bloc de la mida del paper (`sys.session('undo', …)`) i el torna amb un `blit`. Dues captures serien cent
vuitanta kilobytes més per a un dibuix, o sigui que el que hi ha és **un sol pas**, i el bloc es llença amb
`sys.session_destroy('undo')` quan la pàgina marxa —un bloc que viu s'escriu a la targeta a cada pausa— (docs/75).

```lua
-- The state of this page, and the pair that writes it and reads it. **Copy this block into the app** and change
-- `kLayout`: it is the same in every app because "which control had the ring" is the same question everywhere
-- (docs/30, docs/45).
local kStateBytes = 1024
local kLayout = 'v1'   -- bumped when a control is renamed or the page changes shape

local state = nil      -- the block: asked once and kept for the life of the app
local function the_state()
  if state == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state = block
  end
  return state
end

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape(text)
  -- **A Lua pattern does not escape with a backslash** —`%` is its escape— so one `\\` in the literal is one
  -- backslash in the text, and `\\(.)` would be asking for two of them (found by running this very snippet, 0.189.12).
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

-- **What the page is now**, one line per thing: the four numbers, the checkboxes and the boxes.
local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.check or {}) do
    lines[#lines + 1] = 'check:' .. name .. '=' .. (value and '1' or '0')
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

-- **What the page was**: `nil` when there is nothing to read back, or when the state is of another shape —a state that is
-- not this page's is worse than no state, because it would put the ring on a control that no longer exists.
local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **El bloc és de mil vint-i-quatre bytes i el que s'hi escriu és més curt** (0.189.52): el que hi ha darrere és el zero
  -- amb què el nucli va fer el bloc, i una línia amb zeros al darrere no és cap valor —`tonumber` en treu `nil` i un nom
  -- deixa de ser el nom—, o sigui que el text s'acaba a la primera marca de zero. **Aquest forat va fer que cap app tornés
  -- on era**: el bloc es llegia com si fos la pàgina, però l'última línia no valia res o valia zero.
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { check = {}, text = {} }
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    elseif line:sub(1, 6) == 'check:' then
      local name, value = line:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line:sub(1, 5) == 'text:' then
      local name, value = line:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  -- **Un bloc sense ni la línia de la forma no és un estat buit, és un bloc que no és d'aquesta pàgina**: an empty session
  -- reads as nothing, so an app that is opened for the first time builds its page and decides everything itself.
  if first then return nil end
  return now
end
```

- **Els números tornen com a text** (`now.page` és `"2"`): l'app fa `tonumber` i **acota** el valor abans de fer-lo
  servir (`math.min(math.max(1, page), #pages)`), perquè una llista que avui té tres pàgines i ahir en tenia cinc no pot
  deixar la pàgina en una que no existeix.
- **El text s'acaba a la primera marca de zero** (0.189.52): `read(0, 1024)` torna el bloc sencer i el que s'hi ha escrit
  és més curt, o sigui que el que hi ha darrere és el zero amb què es va fer —i el de la pàgina que era més llarga abans—.
  Sense tallar-hi, l'última línia arriba amb zeros al darrere i no val res: `tonumber` en treu `nil` i un nom deixa de ser
  el nom. **És el forat que va fer que cap de les apps que ja tenien el bloc tornés on era**, i el tros de `load_state` que
  el tanca és part del codi que es copia.
- **El focus va pel nom i no pel número**: els noms són de l'app (`'ok'`, `'search'`, `'tab-settings'`) i el número d'un
  control és un forat de la taula de llenços que canvia quan la pàgina es torna a fer.
- **Un `nil` de `sys.session` no és cap error**: vol dir que no hi ha hagut lloc per al bloc i l'app va sense record.
- **I una funció que es desa abans de la seva declaració és un global que no existeix** (0.1.11): `local function cellAt(...)`
  just fa un `local` en la línia on és, o sigui que un `save_state` escrit **més amunt** al fitxer i que crida `cellAt` es
  compila com un `GETGLOBAL` i el que troba és `nil` — «attempt to call a nil value (global 'cellAt')» cada cop que aquell
  camí s'obre, i el camí és el que una alarma fa servir—. El que es declara abans és **el nom** (`local cellAt` a dalt), i la
  declaració de debò més avall hi assigna (`cellAt = function(...)`), o el `local` de baix tornaria a fer ombra al nom. Ho va
  patir el Tetris des de la 1.0.7 fins a la 0.1.11: la demostració que una alarma aparta petava i el que quedava al vidre era
  la pàgina de l'error.
- **I el bloc no sobreviu a una arrencada de debò** (0.189.167): the system throws the `state` of every app away as it boots, so
  a page never comes back to the shape of yesterday —una pestanya, una pàgina d'una llista, un anell—, que és el que fa una app
  quan canvia de forma i la forma vella ja no vol dir res. **És el `state` i no tot**: les claus propies (`apps`, `index`…) i el
  que l'app té a `fs.data` es queden. **I la tornada d'un son profund no és una arrencada de debò** (0.189.176, l'amo: *«Al
  tornar d'un deep sleep no has d'esborrar les sessions state»*): allà el `state` es queda, perquè la placa torna a la pàgina
  que tenia i `restore_session` la reconstrueix amb el que hi havia al disc.

### Quan es desa i quan es llegeix

| Moment | Què es fa |
|---|---|
| **En construir la pàgina** (`build()`) | es llegeix el bloc **abans** de col·locar res, i la pàgina es fa amb la pestanya, la pàgina i el focus que diu |
| **Cada vegada que la forma canvia** | es desa: una pestanya triada, una pàgina girada, una casella premuda, una lletra escrita, una fila marcada. **Escriure al bloc és copiar un kilobyte a la PSRAM**, no una escriptura al disc: costa el que costa una línia de text |
| **Abans de marxar a una sub-vista** | es desa, i la sub-vista que torna el llegeix i deixa la pàgina com era |
| **`on_pause`, `on_save` i `on_close`** | les tres portes que el shell crida quan l'app s'acaba (docs/40): es desa aquí **també**, perquè una app pot no haver vist venir el tancament |
| **Apagar o reiniciar la placa** | no és cosa de l'app: el nucli desa tots els blocs abans de plegar (0.189.11, docs/75) |
| **Arrencar la placa** | **el `state` de totes les apps s'esborra** (0.189.167, l'amo: *«el session state de totes les apps s'ha d'esborrar al iniciar el sistema»*): la forma d'una pàgina és la d'una tirada i una arrencada comença pel principi. El que una app recorda **dins** de la mateixa tirada no es toca —el bloc es desa quan l'app s'acaba i es torna a llegir quan s'obre—, i les altres claus (`apps`, `index`…) tampoc: el nucli oblida aquesta i només aquesta (`session::forget_key("state")`, la mateixa porta que `sessions destroy state`) |
| **Tornar d'un son profund** | **no s'esborra res** (0.189.176, l'amo: *«Al tornar d'un deep sleep no has d'esborrar les sessions state»*): a deep sleep is not a run that ends —the board goes down with the page of a person and comes back to it, i el `state` del disc és el que fa que `restore_session` la torni a fer tal com era—. El que distingeix les dues arrencades és la marca que el son deixa al magatzem (`power::coming_back_from_a_sleep`), i es consumeix amb la que la llegeix: la següent arrencada sí que comença pel principi |

### Quan la vista canvia de forma

La primera línia és la forma, i **quan una app canvia el nom d'un control, en treu un o n'afegeix un de nou, `kLayout` puja
de número** (`v1` → `v2`). L'state d'abans es llença i la pàgina arrenca com una app nova: és millor que un cercle en un
control que no existeix o una casella que es diu igual que una altra cosa. **I no es migra**: migrar una forma de la vista
d'una versió a una altra és codi que ningú no tornarà a mirar.

### El que **no** hi va

- **Preferències**: el tema, la unitat, l'idioma, l'ordre, la mida de la lletra triada per la persona → `/cfg` o
  `fs.data` (docs/40, docs/70).
- **Els documents i les dades de l'app**: la partida del 2048, el llibre obert, les notes → el seu fitxer amb `fs.data`.
  La *posició* on era el llibre és forma; el llibre és dada.
- **El que l'app torna a construir llegint el disc** (una caché, una llista de fitxers): això és una altra sessió, amb la
  seva clau (`apps`, `index`…), no `state`.
- **Res del maquinari ni de la persona**: ni la bateria, ni l'hora, ni el nom.

**I una pàgina que dibuixa una cosa que costa fer-la torna a dibuixar-la d'una còpia** (0.189.26): la galeria de tipus de
lletra (`fonts`) desa **una mostra de cada cara per sessió** —el nom de la font dibuixat amb la seva pròpia lletra— i el
títol de la fila és un `cv:blit` d'aquell bloc i no una lletra composta a cada obre. **I només les de la pàgina que es veu**
(0.189.30, l'amo: *«Carrega de les sessions només els tipus de lletra que et calen per aquesta pàgina … No les carreguis
totes de cop»*): les files es fan buides i el títol es demana quan la fila és al vidre i quan una pàgina gira, o sigui que
un prestatge de nou cares no obra nou cares per ensenyar-ne tres. La clau d'una sessió és de quinze
bytes i un nom de fitxer és més llarg, o sigui que la clau és un hash del nom (`s1a2b3c4`) i **el capçal del bloc diu de
quin fitxer i de quina mida és**: un nom que caigués a la mateixa clau es veu al capçal i una cara que ha canviat es
torna a dibuixar. És el mateix patró que la caché d'icones del llançador, amb el seu número de versió al capçal
(docs/75).

### Per què una sessió i no un fitxer

Perquè el bloc viu a la PSRAM mentre l'app corre —desar-hi és una còpia, i una pàgina que gira cada dues-centes
mil·lisegons no toca la targeta— i **el disc el fa el nucli** quan toca: en tancar l'app, quan la memòria va curta i abans
d'apagar (0.189.7 i 0.189.11, docs/75). Un fitxer propi seria el mateix amb la meitat de garanties, i el dia que
l'allocator va curt la caché del fitxer no es podria tornar. I es pot esborrar d'una comanda: `sessions destroy [<id>
[<key>]]` o `sys.session_destroy(key)` des de dins de l'app (docs/75).

## Una sessió del shell (0.159.0)

**El shell és del sistema i no del fil** on li toca parlar. `sys.shell()` en demana una sessió i torna un objecte
amb les tres canonades d'una —`stdin`, `stdout` i `stderr`—, i el shell que hi ha a sota és el mateix que atén el
prompt: la línia que s'escriu al primer és una comanda que el sistema executa, el que contesta surt pel segon i el
que es queixa pel tercer. Sense consola al mig, **sense prompt i sense eco**: una canonada no és un terminal, i el
que llegeix l'app és el que la comanda ha dit i res més (docs/75).

```lua
local sh = sys.shell()
if sh == nil then
  console.print('sense sessió')
  return
end

sh.stdin:write('version\n')          -- una comanda per línia, com al prompt
local said = sh.stdout:read()        -- el que ha contestat (cadena; buida vol dir res encara)
sh.stdin:write('no_existeix\n')
local why = sh.stderr:read()         -- el que s'ha queixat, pel seu costat
sh:close()                           -- o escriure 'exit\n' al stdin, que és com es deixa un shell
```

- **`stdin:write(text)`** → `true` si el shell l'ha pres. Una línia acaba amb `\n`; un `\r` s'ignora, perquè un
  terminal n'envia dos i una canonada un. Una línia de més de **127 bytes** es rebutja i es diu pel `stderr`.
- **`stdout:read([màxim])`** i **`stderr:read([màxim])`** → el que hi ha ara mateix, fins al màxim (1 024 B com a
  sostre); una cadena buida és una canonada buida i no el final de res.
- **`sh:dropped()`** → quants bytes s'han perdut perquè ningú llegia. És el número que diu que una app s'ha
  quedat curta de lectura; **el shell no s'atura mai per una canonada plena**.
- **`sh:close()`** o un `exit`/`logout` al `stdin`: la sessió s'acaba i les canonades es tornen. El `__gc` ho fa
  igual si l'app s'oblida.
- **`lua` no es pot demanar des d'una sessió**: l'intèrpret és del prompt de la consola i pinta una vista seva; el
  shell ho diu i no ho fa. `run` tampoc, perquè una app ja és al davant quan demana la sessió.
- **El que costa**: 1 024 B de respostes i 256 B de queixes **demanats al heap** mentre la sessió viu, i res quan es
  tanca. **Una sessió alhora**: la segona rep `E_BUSY` amb el motiu, i no una cua que ningú buida (docs/75).

### La shell no executa cap comanda: les fa el fil de sistema (0.190.245)

L'amo: *«l'app va per el seu fil d'execució i la shell terminal al port serie va en un altre. Per això tota execució amb "run ...." o "comanda"
ha d'executar-se al fil de sistema»*. A la placa la shell viu en una **tasca seva** (docs/50) i el vidre, l'intèrpret i l'app són del **torn**,
o sigui que la shell **llegeix, fa l'eco i res més**: la línia que una persona ha acabat —la del terminal o la del camí de bytes— es deixa a
`kernel/orders` i el torn l'executa al començament de la volta següent amb el mateix `execute` de sempre. No hi ha cap comanda que es faci
fora del fil de sistema, ni `run`, ni `kill`, ni `splash`, ni `panel`.

- **La cua és de quatre línies de cent vint-i-vuit bytes**, amb **mutex**, i el que no hi cap es refusa en veu alta: una comanda perduda en
  silenci seria una tecla que no ha fet res.
- **`kill`** és la comanda que faltava: tanca l'app que és al davant, i sense cap app diu que no n'hi ha.
- **I tota arrencada passa per una sola porta** (0.190.251): `shell::start_a_page(AStart)`, amb els camps nomenats (`id`, `path`, `card`,
  `come_back`, `wash`, `alarm`, `late_ms`). **`wash`** (0.190.294, l'amo: *«la pantalla queda bruta del dibuix d'sleep i es queda al tornar a
  home… afegeix un paràmetre bool per netejar abans de tornar a l'app (per defecte false)»*) és el que fa que el sistema renti **tota la vista
  amb un `gc16` abans que l'app dibuixi res**: la primera pàgina d'una app pinta només el seu damage, i la tinta del dibuix del son es quedava
  als forats. El posa el camí del son i, de sèrie, és fals. Les deu portes que arrenquen una pàgina —la persona, el llaçador, el rellotge, el pany, la memòria i una app
  que en demana una altra— diuen què volen en lloc de passar sis booleans posicionals, que és el que va fer que la comanda `home` ensenyés la
  targeta que l'arrencada li treia (docs/40).
- **`run <una altra>` segueix tancant l'app que hi ha al davant**: una app al vidre alhora, i això no ho canvia qui executi la comanda. El que
  canvia és que ara qui la executa és el torn, o sigui que `run` no pot deixar el vidre a mitges (docs/50).
- **Al PC no hi ha cua a efectes pràctics** (`pal::tasks_are_here` diu que no): el torn serveix la consola ell mateix i buida la cua dins del
  mateix torn, que és el que la suite i l'emulador esperen (docs/85).

### La pàgina de casa és una comanda (0.190.247)

L'amo: *«Mira que és fàcil tu!, shell fa "run home_eink &" només entrar i santes pàsques!»*. Fins avui `kernel::boot` cridava `shell::start_app`
i la pàgina del sistema —amb el seu primer dibuix, que en una T5S3 són centenars de mil·lisegons per pàgina— passava **dins de l'arrencada**.
Ara passa el mateix que amb qualsevol altra comanda: `shell::ask_for_the_home_app()` escriu `home` a `kernel/orders` i el
torn l'executa al primer torn.

- **La comanda `home` i no un `run … &`** (0.190.249): la pàgina de l'arrencada **no vol targeta** —el vidre ja té la imatge del boot— i `run`
  no té cap manera de dir-ho, o sigui que `home` arrenca l'app de `cfg home` sense targeta i al darrere del prompt. És una paraula que el
  tabulador ja oferia i que no tenia cap mà que la contestés, i ara la té.
- **`&` perquè el cable és de la persona**: l'app és al vidre i el prompt és viu, que és el que es volia. Una app que en demana una altra des
  del llaçador **segueix essent del fons** (0.160.0), o sigui que el comportament és el mateix per a tot el que s'arrenqui des d'allà.
- **La consola viatja amb la cadena, i això és la regla** (0.190.278, l'amo: *«vull que les apps heretin l'estat del terminal. Si tanco o vaig a
  home o faig back… Si he arrencat amb una app a primer plà de terminal tot a primer plà. Si ho faig amb una app desenganxada els seus fills
  també ho han de ser. L'app home s'arrenca com a detached el primer cop»*). Cada pàgina que arrenca es queda la consola de la que hi havia:
  `app.run`, la tornada quan una app s'ha acabat o l'han tancada, la pàgina de casa que torna, una alarma que puja, la clau de la casa del
  tauler, el pany i el despertar. El que decideix és **qui ha arrencat el primer graó**: el boot arrenca la casa **al darrere del prompt**
  (`Wire::kDetached`) i tot el que en pengi és del fons; un `run x` escrit al prompt arrenca **al davant** (`Wire::kAttached`) i tot el que en
  pengi és del cable, home inclòs.
- **Per què va caldre dir-ho dues vegades** (0.190.276 i 0.190.278): la primera versió va fer que la pàgina de casa fos **sempre** del fons, i
  allò tancava el forat (tancar una app amb la creu o amb el pessic deixava el llaçador amb el cable a la mà: *«el shell perd el control del
  serial i es veu el log del programa»*) però deixava l'amo sense cap manera de veure la seva pròpia pàgina al cable —*«si ara l'app home
  sempre arrenca desenganxada del serial, com la depuro llavors?»*—. La regla d'ara no té excepcions per app i sí un sol lloc on es diu:
  `AStart::wire`, que la porta única llegeix (`kOfThePageBefore` hereta, `kAttached` i `kDetached` ho diuen). `close_app` deixa l'estat de la
  pàgina que marxa a `g_was_detached`, que és el que hereten les que arriben quan no n'hi ha cap al davant (docs/30, docs/50).
- **Una app enganxada no és cap presó**: `␛` tres cops i `!!exit` continuen tancant el que hi ha al davant encara que el cable sigui seu,
  i el prompt torna tot seguit (docs/30). **Si l'app no llegeix el consola, la sortida és `kill`** (1.1.20): aquella app no rep bytes i el
  camí de l'emergència és el del sistema —les línies tornen a ser de la persona, `kill` tanca la pàgina i `reboot` la placa—.
- **El que es deixa enrere**: la imatge de l'error (`splash::kOops`) d'una placa que no troba la seva app; el que la diu ara és el `run` mateix
  al cable, que és una resposta més precisa i no una imatge (docs/50).
- **La pàgina del pany no canvia**: `device_lock` la demana ell quan s'obre (`cfg home`), com sempre (docs/40, docs/60).
- **I una banda pot fixar el seu** (1.1.22, l'amo: *«l'app camera_on_demand ha de ser l'app d'arrencada HOME a la placa camera-f»*):
  `-DLUNOK_HOME_FIXED=1` fa que el nom de sèrie del build **mani sobre la memòria** —la clau `cfg/home` no es llegeix—, i `cfg home`
  refusa el canvi dient-ho (`cfg: this board starts camera_on_demand and its store is not asked (LUNOK_HOME_FIXED)`). És per a una
  placa que neix per fer una sola cosa i que no té ningú que li escrigui una comanda: la TimerCamera-F ha arrencat més d'un cop al
  prompt amb la memòria d'una vida anterior. La resta de bandes no el tenen i `cfg home` mana com sempre.
- **Un nom desat que aquesta placa no té no és una pàgina** (1.1.19): `LUNOK_HOME_APP` és **el nom de sèrie** de cada banda i la
  memòria (`cfg home`) el substitueix per sempre més quan una persona en tria un ([cfg.cpp:655](../lib/kernel/src/cfg.cpp)) — o sigui
  que una placa que ha canviat de feina, o que ha quedat amb el nom d'una app que vivia a la targeta i la targeta no hi és, arrencava
  amb una línia al registre i el prompt, que en una placa sense cable és un vidre sense pàgina. Ara `shell::the_home_that_opens()` és
  l'única resposta: el nom desat si és una app d'aquesta placa, i si no **el nom de sèrie del build**, amb un avís
  (`[W][HOME] *about is not on this board; the page of the start is home_eink`). **La memòria no es reescriu**: el nom de la persona
  torna a manar el dia que la seva app hi torni a ser, i una placa que no té ni el seu nom de sèrie es queda sense pàgina com sempre.

## L'app `shell`: el terminal amb pestanyes (0.162.0, els menús des de la 0.189.29)

**`apps/shell` és el shell del sistema al vidre i no una segona implementació**: cada pestanya és una
sessió de `sys.shell()` i l'app només fa de pàgina. La composició és la d'un terminal —**la barra de
menú a dalt, les pestanyes a sota i la caixa negra amb lletra blanca** la resta—, i per això no
s'assembla a cap document del sistema: aquí no es llegeix, aquí s'escriu.

| La peça | Què fa |
|---|---|
| `ui.menu_bar` amb **File** i **Commands** | els menús són **del sistema** (0.189.29, l'amo: *«ha de ser amb menús contextuals com l'editor. Has fet una guarrada amb botons i vistes extra. Usa sempre que puguis UIControls»*): `File` té `New session`, `Rename session`, `Close session` i `Close others` —les dues de tancar amb `enabled = false` quan no es poden fer— i `Commands` té **els temes** |
| `ui.menu` per tema | **la llista de comandes no cap en un menú** (el nucli en respon cinquanta i un `ui.menu` en té dotze), així que `Commands` ofereix els temes —`Files`, `Disk`, `Apps`, `System`, `Power`, `Time`, `Network`, `Hardware` i `Other`— i un dit sobre un tema obre una targeta amb les seves paraules. Un mot que el nucli afegeixi i que la taula no conegui va a `Other` i no es perd |
| `ui.tabs` amb `closeable = (#tabs > 1)` | una pestanya per sessió. **La creu hi és només quan hi ha més d'una**: l'última no es pot tancar (l'amo: *«Pot tancar-les totes menys l'última»*), i la pàgina tampoc no la deixa per `File`. **Un toc llarg sobre una pestanya en pregunta el nom** en una targeta del sistema (`Cancel` / `Name it`), i el nom arriba al bloc de `state` |
| `ui.textbox_multiline` amb `color = 15`, `background = 0` i `blink = true` | el full del terminal. **La lletra blanca sobre negre és una decisió de la pàgina**, i el color 0 no vol dir «sense color» sinó negre. `blink` és el que fa que el cursor hi sigui amb el teclat baixat |
| `session.stdin:write` / `stdout:read` | el que una persona escriu a l'última línia se'n va a la sessió; el que la sessió contesta s'afegeix al text de la pestanya |

- **La caixa pren tecles sempre, i el que cau abans del prompt es torna a posar** (0.189.29): la regla
  de «la caixa és de només lectura i l'última línia no» era certa com a idea i **no es podia complir**,
  perquè el sistema pregunta `readonly` i `keyboard` **en el moment del toc** i el toc que havia de
  moure el cursor anava a una caixa que deia que no prenia tecles: la banda no pujava mai (l'amo:
  *«Tampoc li funciona el teclat, polso sobre el cursor i no es desplega»*). Ara `readonly` és fals
  sempre i `on_the_line` **desfà** qualsevol edició que no comenci pel text de la pestanya i el prompt.
- **Una línia que acaba en salt de línia és una comanda** i surt del full: el shell és qui l'ecoïa, i
  la resposta torna per `stdout` com tota la resta. Una línia que no acaba en salt es queda a la
  pàgina, que és el que fa un terminal mentre s'escriu.
- **La creu és una promesa**: `on_close` crida `session:close()` abans de treure la pestanya. Una
  pestanya que marxa amb la sessió oberta deixa una sessió que ningú no llegeix (i la segona sessió
  rep `E_BUSY`, o sigui que la pàgina es quedaria sense cap pestanya nova possible).
- **La tinta és la justa** (0.189.29, l'amo: *«L'app ha de refrescar el mínim possible. Només les zones
  afectades i amb qualitat de tinta adient (la justa i necessària per tapar el que hi ha)»*): els
  controls es fan **una vegada** i `layout()` els torna a col·locar quan la vista canvia (la banda del
  teclat, la pantalla sencera), en lloc d'alliberar-los i fer-los de nou a cada canvi; una línia que
  arriba és un `du` de la caixa —escriu a sobre del que hi ha sense parpellejar— i una pàgina que no ha
  canviat no paga cap tinta.
- **I la vista es recorda** (0.189.29): `state` desa `tabs`, `tab` i un `text:t<n>`/`text:l<n>` per
  pestanya —el títol i **les últimes línies** del terminal—, i el segon obre torna amb les mateixes
  pestanyes, els mateixos noms i la mateixa pestanya al davant. **La sessió no torna** —un tub d'una app
  que s'ha anat és un tub de ningú— i el que torna és el que una persona llegeix: el seu tros de
  scrollback amb sessions noves a sota (docs/45).

## Saber on s'executa

Una app pot acabar corrent en una placa que no ha vist mai. `sys.board` és l'única cosa que li diu
on és, i és **el nom que la placa té a `platformio.ini`** (`board = m5stack-atom`), no cap àlies
inventat pel sistema. Al PC no hi ha cap placa ni cap línia `board =`, i la manera de no inventar-ne
cap nom és dir quin model fa l'emulador: `sys.board` respon aquest model (l'ATOM si no es diu res) i
`sys.emulator` diu, a part, que el maquinari de sota és fals.

| `sys.board` | Què hi ha | Què no hi ha |
|---|---|---|
| `m5stack-atom` | consola, LittleFS, NVS, ràdio Wi-Fi amb TLS, provisioning, son, un llum, un botó, un port Grove I2C | pantalla, bateria, teclat, targeta SD, sensor inercial |
| `m5stack-atom-matrix` | el mateix, amb **vint-i-cinc llums** i un **sensor inercial** | el mateix que el Lite |
| `m5stack-paper` | el mateix que el Lite pel que fa al xip (consola, disc, NVS, ràdio amb TLS, provisioning, son), amb **tres tecles**, **targeta SD** al slot (a `/sd`) i sense cap llum | pantalla, bateria, toc i sensor, encara (docs/90) |
| `ttgo-t-koala` | el mateix que el Lite pel que fa al xip, amb **4 MB de PSRAM mapejada** (8 MB al xip), **targeta SD** a `/sd` i un **LED verd** a GPIO5 | pantalla, tàctil, sensor, tecles, indicador de bateria i apagar-se, encara (docs/50, docs/95) |
| `lilygo-t5s3-epaper-pro` | el mateix que el Lite pel que fa al xip, amb **un botó** —el de l'expansor, a la cara dreta—, **targeta SD** a `/sd`, vidre, tàctil i **una llum**: la **retroil·luminació del vidre**, que es demana com qualsevol altra (docs/50) | sensor inercial i indicador de bateria, encara |

Al PC la taula d'un model és la de la placa **amb les peces falses a sobre** (docs/85): l'emulador té el
dial de tecles, el panell i el sensor alhora perquè el que no hi és no es pot provar. Aquí és on entra
`sys.emulator`, que és **cert només al PC** i no és el mateix que preguntar `sys.board == "emulator"`
(que ja no passa mai): el nom diu on ets, el booleà diu que el maquinari és de mentida.

Com s'ha de fer servir: **mirar primer i decidir després**, mai suposar. Una app que dibuixa a una
pantalla que potser no hi és:

```lua
if sys.board == "m5stack-atom" then
  -- el camí pensat per a aquesta placa
elseif sys.emulator then
  -- al PC no hi ha maquinari de debò: es prova la lògica i prou
end
```

Dues regles:

- **La comprovació grossa és el nom de la placa; la fina és `sys.caps()`**, que diu què té de debò
  aquesta banda. El nom serveix per als casos en què canvia **la manera** de fer servir el maquinari,
  no només si hi és o no.
- **Un nom desconegut no es pot ignorar.** Si `sys.board` no és cap dels que l'app entén, ho diu i
  surt; no es queda provant maquinari a cegues.

### L'API és la mateixa a totes les plaques, i és la crida qui diu que no (0.190.183)

L'amo: *«Deixa lua com està, simplement retorna que no es possible. L'API hauría ser igual per tots, si no quina gracia té?»*. Fins a la
0.190.182 les taules de la pàgina —`ui`, `canvas`, `keyboard`, `font`, `epub` i `term`— **no existien** en una placa sense vidre, perquè el
seu codi no es compilava (0.179.9). El que veia una app era:

```lua
attempt to index a nil value (global 'ui')
```

i això és una mentida sobre l'API: diu «aquesta funció no és d'aquest sistema» quan el que passa és «aquesta placa no pot fer-ho». **Ara les
taules hi són a totes les plaques i la crida contesta**:

```lua
local box, why = ui.label(120, 24)
-- box = nil, why = { code = 'E_UNSUPPORTED', message = 'this board has no display' }
```

O sigui que una app es pot escriure una vegada i comprovar a la resposta, i no ha de preguntar de quina placa és abans de decidir si el codi
pot existir. **`sys.caps().display` continua sent la manera de saber-ho abans de dibuixar res** —preguntar és més barat que provar—, però ja
no és l'única porta: una crida que no es pot fer torna `nil, error` com qualsevol altra.

**El que continua sense compilar-se és el maquinari**: la pàgina sencera del nucli (`ui.cpp`, `font.cpp`, `book.cpp`, `splash.cpp`,
`display.cpp`, `bar.cpp`, `touch.cpp`) i les llibreries que els donen suport (`epub`, `zip`, `inflate`, `ttf`, `img`) queden fora del build
amb un `LUNOK_GLASS 0`, i `no_glass.cpp` respon els mateixos símbols amb una resposta curta. El que canvia és el **pont de Lua**, que és el
mateix a tot arreu: 79 KB de codi i 840 B de RAM a l'ATOM, que és el preu de tenir una sola API (docs/50, docs/75).

**I el QR no s'hi inclou** (l'amo: *«jo no em desfaria de qr si te possibilitat de generar un text ASCII»*): `qr.encode` torna `modules`, la
matriu de mòduls, o sigui que una placa sense vidre el pot imprimir en text pel port sèrie o en una pàgina d'un SoftAP.

## `apps`

**La porta de les apps, per a un llançador** (0.153.0, i 0.154.0 amb els noms i el manifest separats). El sistema és qui
sap què hi ha al disc —`/apps` és la porta de `kernel::apps`, amb els dos discs junts (docs/40)—, i una app que ho
llegís caminant `/apps` seria un segon lector del mateix fitxer.

| Crida | Torna | Notes |
|---|---|---|
| `apps.list()` | taula de cadenes | **Els noms de la porta i res més**: un `id` per app, en l'ordre que el disc els dona. **No obre cap manifest**, o sigui que és el que un llançador pot ensenyar de seguida —el nom amb una icona genèrica— i el que arriba abans que el disc tregui res |
| `apps.opener(name)` | `id, commutadors` o `nil, error` | **Qui obre un fitxer, preguntat als manifests** (0.190.257): l'`id` de l'app que diu que obre l'extensió de `name` i els commutadors que aquella app demana quan un navegador li dona un fitxer (`opensArgs`, que és com l'`Editor` diu `-ro` sense que el navegador sàpiga què és un editor), o `nil` i la frase que nomena l'extensió que ningú no vol. **L'extensió es llegeix de l'últim punt i en minúscules**, o sigui que una targeta escrita en un ordinador (`FOTO.PNG`) és la mateixa mena de fitxer aquí que allà; **guanya la primera app que la demana**, en l'ordre de la porta, perquè dues apps que obren `.txt` és una decisió que algú va prendre posant-hi primer la que vol; i **un nom amagat no té obridor a posta**: el `.foto.png.cache.ics` del costat d'una foto és una miniatura i obrir-lo seria oferir el cau com si fos el fitxer. És la pregunta del vell `paperos.opener` i viu al sistema pel mateix motiu que `apps.info`: els manifests són de la porta, i un segon lector és el que s'equivoca (docs/40, docs/45) |
| `apps.judge(text[, id])` | `true` o `false, why` | **Si aquesta placa pot córrer un manifest que no és al disc** (1.0.5): el text sencer d'un `manifest.json` passa pel mateix lector i les mateixes tres comprovacions que una app de `/apps` —les plaques, les taules i el maquinari—, i el que torna és la resposta del sistema i no una segona opinió. La botiga és qui el fa servir abans d'instal·lar res (docs/40, docs/41) |
| `apps.info(id)` | taula o `nil, error` | **El manifest d'aquella app**, llegit quan l'app ho demana: `{id, title, icon, version, launcher, card, works_here}`. `icon` és **el camí que el disc contesta** (`/apps/<id>/res/icon.png`), o `""` si el manifest no en nomena cap; `version` és el `"version"` del manifest tal com l'escriu (`"0.2.0"`), o `""` si no en porta (0.189.22: és el número que deixa saber a un llançador que la cel·la que té guardada és d'una app d'abans); `launcher` és el `"launcher": true`; `card` diu de quin disc ha sortit i `works_here` si aquesta placa la pot arrencar. El no diu per què (`E_INVAL`): un nom que la porta no té, o un manifest que aquest sistema no llegeix; **i des de la 1.0.5 porta `why` (la frase quan no hi corre), `needs` i `permissions` del manifest i la resta de la fitxa** (`boards`, `author`, `entry`, `description`), perquè cap pàgina de detall hagi de tornar a obrir el manifest. **I des de la 1.0.10, `optional`**: el maquinari que la pàgina aprofita si la placa el té i de què no depèn —el receptor del mapa—, que no és cap motiu perquè `works_here` digui que no (docs/40) |

**Per què són dues crides i no una** (0.154.0): una pàgina que espera tots els manifests i totes les imatges abans
d'ensenyar res arriba tard, i una app lenta o un manifest trencat atura les altres. Amb les dues, el llançador dibuixa
els noms de cop i va demanant el manifest d'una app per torn: cada cel·la passa del nom del disc i una lletra a la icona i
el nom de debò, i les que no es poden llegir queden amb el que se'n sap.

**El que no hi és**: les apps d'una altra placa **surt a la llista** (una app que hi és i no es pot arrencar és una cosa que
una persona ha de poder veure i entendre, i `apps.info` ho diu amb `works_here`), i l'app que és un llançador **surt**
amb `launcher` a `true`: el filtre és de qui dibuixa la graella, no de la porta. `home_eink` és el llançador d'aquest
sistema i és el primer client d'aquestes dues crides.

**I el llançador no les fa totes cada cop** (0.179.0): `home_eink` guarda els manifests i les icones ja descodificades
en una **memòria de sessió** (`sys.session('apps', …)`, més avall) i, quan torna —que en una placa de tres tecles és cada
cop que una app s'acaba—, la pàgina és sencera **al primer torn**: el log diu `home: cache warm, 10 apps, 9 pictures` i no
hi ha cap `home: app`, perquè la cua de manifests és buida i cada icona és un `cv:blit` d'un bloc i no una lectura ni una
descodificació.

**I la porta es pregunta després de la pàgina, no abans** (0.179.1): amb un bloc calent el llançador dibuixa la graella
**sense llegir res** i és el **torn següent** el que demana `apps.list()`; si la llista és la de la pàgina no passa res, i si
una app s'ha instal·lat o desinstal·lat en aquesta sessió la pàgina es torna a fer amb la llista de la porta i només es
demana el manifest de les que són noves. El log d'un retorn diu, en aquest ordre, `home: cache warm, …`, `home: 10 cells`
—la pàgina, del bloc—, `home: 10 ids: …` —la porta, que hi està d'acord— i cap `home: app`; i el d'una app instal·lada
diu `home: 11 ids`, `home: 11 cells` i `home: app newone` (mesurat a l'emulador amb una carpeta posada a la targeta
mentre corria).

**I el que la pàgina no dibuixaria no compta com un canvi** (0.189.19): la porta llista l'app que necessita una altra placa
i la que és un altre llançador, i la pàgina no en dibuixa cap de les dues. Descobrir-ho un torn més tard, a la cua, feia
**una altra pàgina sencera** per una cel·la que no hi era mai, i passava **a cada arrencada**, perquè el bloc només guarda
el que la pàgina ha dibuixat i la porta sempre en contesta una més. Mesurat: el llançador pintava el vidre **tres vegades**
en tornar (`gc16` de la pàgina del bloc, `gl16` de la llista de la porta i `gl16` sense l'app que no hi corre); ara el
filtre es fa **abans de comparar**, amb **una lectura de manifest per id que la pàgina no coneixia** —la mateixa que la cua
hauria pagat d'un en un—, i la pàgina que no canvia **no es torna a fer**: una sola pintada.

**I una versió de menys és una cel·la que menteix** (0.189.22, l'amo: *«Si tens una app en una versió anterior has de
descartar l'entrada d'aquesta app del caché de la sessió "apps" per refrescar l'icona i el numero de versió»*): el bloc
desa la **versió** de cada app a més del títol, la icona i el número del dibuix, i en tornar el llançador **comprova una
app per torn** contra el disc —no totes de cop: el mateix ritme amb què arriben els manifests quan la caché és freda, i la
pàgina ja és al vidre—. Quan el número ha canviat, la cel·la es torna a pintar amb l'**icona del disc** i el **títol nou**,
el seu dibuix es torna a desar **al mateix número** (l'app és la mateixa app) i el bloc queda amb la versió d'avui; el log
diu `home: alpha is 0.2.0 (was 0.1.0), the picture is read again`. Un manifest que avui no es pot llegir **no esborra** el
que hi havia, i una versió buida al manifest també compta com un canvi (una app sense número no és una app que no ha
canviat). Com que el registre va néixer sense aquest camp, el bloc porta ara la marca `HEC3` (0.190.279, i abans `HEC2` per
aquest mateix motiu): el primer arrencament després d'un canvi de format és una caché freda i prou.

**I el registre diu la icona pel nom de dins i no pel camí sencer** (0.190.279): `apps.info` dona el camí absolut
(`/apps/about/res/icon.png`) i trenta-una de les trenta-dues apps del disc diuen exactament `res/icon.png`, o sigui que el
bloc desava 802 B del 1 697 de la llista —gairebé la meitat— repetint a cada línia el nom de l'app que ja hi és al costat. Ara
el camp és buit quan és la de sèrie, `-` quan el manifest no en nomena cap, i el camí de dins de l'app quan és una altra: la
llista baixa a 808 B amb les trenta-dues i el que llegia el bloc és el mateix camí que donaria la porta (docs/40, docs/75).

**I el text no té cap sostre** (0.190.279, l'amo: *«Se suposa que no hi ha limits…»*): la llista viu **al final del bloc** i la
capçalera en diu la llargada, amb les imatges davant i a llocs fixos —o sigui que una llista que creix un dia per una app
instal·lada no refreda ni un píxel de les que ja hi eren—. El pressupost és el bloc: si la llista no hi cap, el llaçador en
demana un de més gran (`sys.session` deixa créixer un bloc) i, si la placa no el pot donar, escriu les línies senceres que hi
caben en lloc de no escriure res —que és el que passava amb la finestra fixa de 1 528 B que hi havia des de la 0.179.0—.

**I un registre del bloc no és un manifest** (0.189.28, i és un error que es va veure a la placa): `reconcile` decideix què
ha de tenir la graella preguntant `launcher` i `works_here`, i **el que ve del bloc només porta títol, icona i versió** —
amb els dos camps absents, totes les apps d'una pàgina calenta es llegien com «needs another board» i la graella quedava a
zero cel·les (`12 ids`, dotze «needs another board», `0 cells`). Ara el registre diu el que la pàgina sap de debò —**una
fila del bloc és una fila que aquesta pàgina va dibuixar**, i aquesta pàgina només dibuixa el que corre aquí— i qui té
l'última paraula és la **comprovació d'una versió per torn**, que ara també mira `launcher` i `works_here`: una app que ha
canviat de manifest surt de la graella i la pàgina es torna a fer (docs/40, docs/75).

**I quan la llista canvia amb la pàgina al vidre, el sistema la truca** (0.189.23): `repo install <id>` i `apps remove
<id>` deixen el canvi a la porta de les apps —el número de la llista puja i el registre diu `[I][APPS] the list changed
(install squares), generation 3`— i el bucle del nucli el lliura, **entre dos torns**, a l'app que `cfg home` nomena, amb
`on_event({kind = "apps", what = "install"|"remove", generation = n})`. **No hi ha cap notificació**: el
sistema no pot dibuixar dins d'una app (`ui.notification_bar` és un control que la pàgina pinta, no un canal), i el que hi
ha és el mateix camí que `on_alarm` i `on_light` —un ganxo global, cridat amb la coroutine de l'app suspesa, que **no pot
esperar** i que ha de **marcar i tornar**—. **El nom de l'app instal·lada no viatja a l'event**: la pàgina torna a preguntar
la llista sencera i el nom sortia quaranta bytes de DRAM amunt (docs/75). La pàgina fa la feina al seu torn: `home_eink` posa una marca, torna a preguntar
la llista a la porta i afegeix o treu les cel·les que han canviat, sense tornar a fer la graella sencera (docs/40, docs/75).
Una app que no declara `on_event` no rep res i el registre ho diu; una app que no és la de `cfg home` tampoc, i no cal que
ho rebi: la llista la torna a llegir quan arrenca.

## El recompte d'usos: `cfg sort` i la sessió `usage` (0.189.13, 0.189.14)

**Un booleà del sistema diu si les apps es mostren de la més usada a la menys**, i el comptador és **una sessió d'una
pàgina** i no una taula del nucli:

- **`cfg sort on|off`** (`true`/`false` i `yes`/`no` són la mateixa cosa) és l'ajust —el prompt el té a la llista de
  comandes del README i el seu ús surt a `cfg`—, i **`sys.settings().sort_by_usage`** és com una app el llegeix. Vegeu la
  fila de `sys.settings()` més amunt.
- **El recompte viu a la sessió `usage` de la pàgina que dibuixa la graella** —avui `home_eink`—, amb **una línia per
  app**: `id<TAB>count`. Les claus d'una sessió són de l'app (docs/75), i el nom `usage` és la part que és del sistema: **el
  prompt el llegeix pel nom de la clau i no pel de l'app**, o sigui que un llançador que es digui d'una altra manera funciona
  igual (docs/40).
- **`apps` i el grid diuen el mateix**: la comanda llegeix **els mateixos bytes** (`session::copy`, la memòria si hi és i el
  fitxer si no) i els ordena igual —de més usada a menys i el nom com a desempat—, i a més a més **diu el número a cada
  línia** (`[3 uses]`) perquè una llista en un ordre que no s'explica sembla barrejada. Zero usos no és cap error: és el que
  té una app que ningú no ha obert, i surt després de les que sí.
- **Un recompte no és una preferència i no va a `state`**: el que la persona tria és *si* s'ordena (això és `cfg`), i el
  número és el que la pàgina ha après.

## `app`

| Crida | Torna | Notes |
|---|---|---|
| `app.id` | cadena | El nom del directori de l'app |
| `app.args` | taula o `nil` | `{path, ext, source}` quan l'app s'obre per obrir un fitxer, o quan el prompt la hi apunta: `run editor /data/editor/notes.txt` i una fila de `Files` que la triï són el mateix per a l'app —**i `open` no és cap comanda d'aquest sistema**, encara que aquesta fila la nomenés: el que obre un fitxer és `apps.opener`, i qui la fa servir és el `Files` (0.192.28)—. **I des de la 0.200.54 hi ha `quiet`** quan el vidre encara té el dibuix de la pàgina que torna (l'amo: *«l'epub no hauria de mostrar res i l'usuari no notaria res»*): una pàgina que una finestra d'alarma va apartar torna a un vidre que ningú no ha pintat, i l'app que ho sap **no ha de presentar-hi res** —el que hi ha ja és el que ha de quedar—, o sigui que compon i fa `ui.forget_damage()` (docs/30, docs/60). **No és `restore`**: un son deixa la imatge del son al vidre i la pàgina sí que s'ha de pintar. **I no arriba quan el vidre s'havia adormit** (0.200.59): llavors la finestra no ha pintat res i el comptador no s'ha mogut, però el que hi ha al vidre no és la pàgina i el sistema el despertarà amb un rentat sencer, o sigui que la tornada es pinta com qualsevol altra i `quiet` no hi és. **Des de la 0.120.0 hi ha també `flags`** quan el manifest declara `opensArgs`: la línia de commutadors de l'app (`-ro`), tal com està escrita i sense que el sistema en llegeixi res |
| `app.info()` | taula | `{id, title, version, opens}` de l'app: el que el nucli en guarda, **no** el manifest sencer. **`opens` és la llista sencera** que el manifest declara, amb els noms separats per espais —`"txt md lua"`—; una app que no n'obre cap rep `""` (0.120.0) |
| `app.spawn(fn)` ⏳ | promesa | Crea una tasca; la promesa es resol amb el que torni `fn` |
| `app.exit([code])` | no torna | Tanca l'app; `code` per defecte `0`, i la shell diu `app exit N` si no és zero. **Es pot cridar des de qualsevol lloc**, també des del ganxo d'un control: el comiat és una intenció i no un error, i el torn del nucli el compleix quan el ganxo ha tornat (0.192.49; abans, dins d'un `on_click`, l'error se'l menjava el ganxo i l'app no s'acabava) |
| `app.run(id[, back[, flags[, path]]])` | `true`, o `nil, error` | **Arrenca una altra app** (0.153.0): l'app que hi ha davant es tanca amb els seus comiats i la del `id` ocupa el seu lloc. És **un desig i no un canvi immediat** —qui pregunta és la mateixa app que el intèrpret té a sota, i tancar-la dins la crida destruiria l'estat on la crida corre—: el nucli el porta a terme al final del torn, i fins aleshores `app.run` ha contestat `true` i no ha passat res. **`back` és la tornada i val `true` si no es diu**: quan l'app que s'ha obert s'acaba —o tres tecles la tanquen— la que va preguntar torna a la pantalla, que és el que vol un llançador i l'única manera de tornar en una placa de tres tecles. `app.run(id, false)` és un traspàs sense tornada. **El motiu del no és del sistema**: l'app que es demana a si mateixa, un `id` que no és al disc i una app d'una altra placa es diuen amb el seu `message` (`E_INVAL`), i no passa res més. **`flags` són els commutadors de l'app que s'arrenca** (0.189.161) i li arriben com `app.args.flags`, la mateixa porta que els `opensArgs` d'un manifest; `app.run('appinfo', '-d battery')` és una segona cadena i vol dir els commutadors amb la tornada de sèrie, i `app.args` hi és encara que l'app no rebi cap fitxer. **I el quart argument és el fitxer** (0.190.257): `app.run('editor', true, nil, '/sd/notes.txt')` dona a l'app el camí com el `run` del prompt, i el llegeix a `app.args.path`; és la segona meitat de `apps.opener`, perquè un navegador que ja sap qui obre un fitxer no tindria cap manera de donar-l'hi sense això. Un camí que no hi cap es refusa amb el motiu i no es talla (docs/45, docs/70). **I la consola viatja amb l'app** (0.190.278): una app arrencada des d'una que té el cable se'l queda, i una que ve d'una que era al fons hi deixa la persona, sigui quina sigui —la pàgina de casa inclosa— (docs/30) |
| `app.view()` | enter | **La vista d'una app, per què és el nombre de pàgines que té a sobre de la primera** (0.163.0): `0` és una app que només té una pàgina, i és el que el sistema llegeix quan un pessic demana tornar (vegeu `app.view_push`) |
| `app.view_push()` | enter | **Una pàgina a sobre de la que hi havia** (0.163.0): una app que obre un detall sobre la llista ho diu amb aquesta crida, i torna el nombre nou. És el número el que fa que un pessic doni el detall en lloc de tancar l'app |
| `app.view_pop()` | enter | **La pàgina de dalt, tornada** (0.163.0): la mateixa que baixa el pessic i la que baixa un botó de Tornar. Es queda a zero i no baixa de zero |
| `app.raise()` | — | Demana passar a primer pla (només té sentit dins d'una finestra d'alarma) |
| `app.save(t)` ⏳ | — | Desa una taula petita a `/data/<id>/state.json` |
| `app.restore()` ⏳ | taula o `nil` | Recupera el que va desar `app.save` |

Avui hi ha `app.id`, `app.args`, `app.info()`, `app.exit` i `app.run`; la resta encara no, i cridar-les dona
«attempt to call a nil value». On van: `app.save`/`app.restore` a **M4** (necessiten escriure al disc
i un escriptor de JSON), i `app.spawn`/`app.raise` quan una app els demani. Tot plegat és a
`docs/90`.

## `Promise`

| Crida | Torna | Notes |
|---|---|---|
| `p:and_then(ok[, err])` | promesa nova | Encadena: el retorn passa a la promesa nova (si és una promesa, la segueix) |
| `p:catch(err)` | promesa nova | Igual que `and_then(nil, err)` |
| `p:finally(fn)` | promesa nova | Corre passi el que passi i deixa passar el resultat original |
| `p:await()` | el valor, o llança | **Només dins d'una tasca**; si no, `E_NOTASK` |
| `p:timeout(ms)` | promesa nova | Es rebutja amb `E_TIMEOUT` passat el temps |
| `p.state` | `"pending"`, `"ok"`, `"err"` | Camp, no mètode |
| `Promise.all(llista)` ⏳ | promesa | Es resol amb una taula de resultats |
| `Promise.race(llista)` ⏳ | promesa | Es resol amb el primer que acabi |
| `Promise.resolve(v)` / `Promise.reject(e)` | promesa | Per fer codi uniforme |
| `Promise.is(v)` | booleà | |

**No es diu `p:then`**: `then` és paraula reservada de Lua i només es podria cridar com a
`p["then"](p, ...)`, que és una trampa per a qui escriu una app. El nom és `and_then`.

## `console`

| Crida | Torna | Notes |
|---|---|---|
| `console.write(s)` | enters escrits | Síncrona, amb memòria intermèdia |
| `console.print(...)` | — | `print` global fa el mateix |
| `console.flush()` ⏳ | — | Força la sortida |
| `console.read_line()` | promesa amb la cadena sense `\n` | Una lectura alhora: la segona dona `E_BUSY` |
| `console.read(n)` ⏳ | cadena (fins a `n` bytes) o `nil` | |
| `console.read_byte()` ⏳ | promesa amb l'enter 0–255 | **El proper byte del teclat**, sense línia i sense eco: el que necessita un editor (0.65.0) |
| `console.raw([on])` | booleà | **El teclat és del teclat i no de la línia** (0.65.0): sense eco, sense edició i sense CRLF traduït; es llegeix amb `console.read_byte`. Sense argument diu com està |
| `console.on_data(fn)` ⏳ | — | Mode push: `fn(tros)` per cada tros que arribi |
| `console.is_foreground()` | booleà | `false` dins d'una finestra d'alarma |

**Avui hi ha** `console.print`, `console.write`, `console.read_line`, `console.read_byte`, `console.raw` i
`console.is_foreground`.

### Mode cru: les tecles i no les línies (0.65.0)

Un prompt vol una línia; **un editor vol les tecles**. `console.raw(true)` canvia què és el teclat:

- **No hi ha eco i no hi ha edició**: el retrocés no esborra res i `Enter` no acaba res, perquè el que
  arriba són bytes i el que en fa l'app és cosa seva.
- **Les fletxes arriben senceres**: `ESC [ A` són tres bytes que l'app llegeix com vulgui, i el sistema no
  se'ls menja.
- **`console.read_byte()` és el camí**: torna una promesa amb l'enter del proper byte. Els bytes que arriben
  sense ningú esperant-los **es guarden en una cua de 256** i la lectura següent els troba de seguida, que és
  el que fa que escriure sigui més ràpid que el torn del nucli (docs/75).
- **La sortida d'emergència segueix sent del sistema**: tres ESC seguits tanquen l'app, però una fletxa no
  compta com un ESC. Un `:q!` de l'editor és la porta normal; els tres ESC són la de quan l'app no escolta.
- **`console.raw(false)` la desfà**, i el que hi havia a la cua es llença: mitja línia no és cap tecla i mitja
  tecla no és cap línia.

```lua
console.raw(true)
term.clear()
local b = console.read_byte():await()   -- 27 quan es prem ESC
if b ~= 27 then console.write(string.char(b)) end
console.raw(false)
```

Això és el que fa una app que vol el teclat sencer per a ella: `term` per dibuixar i
`console.read_byte` per llegir (docs/85).

### Mentre una app viu, el teclat és seu

No és una comoditat: és el contracte. Quan una app arrenca, la shell **deixa de mirar el que
s'escriu**; els bytes van a l'app, que els fa servir per a `console.read_line()` o per a res. La
shell torna a escoltar quan l'app tanca.

**Amb una excepció, i és la que va deixar el port mort** (1.1.20): si l'app **no està llegint el
consola** —ni una `console.read_line()` esperant ni el mode cru—, els bytes tornen a ser de la
persona. Sense això, una app sense terminal (`camera_on_demand`, un rellotge, qualsevol cosa que només
fa la seva feina) s'enduia les línies a `finish_console_line`, que no tenia a qui donar-les i les
llençava: el port feia l'eco, treia el `lunok>` i **no executava res** — ni un `ls` ni un `reboot`.
Amb la regla nova el prompt torna a manar mentre aquella app corre, i els bytes passen a l'app el
moment que en demani una línia (`luabind::console_takes_lines()`).

**I la sortida d'emergència canvia de mà en aquest cas**: `␛` tres cops i `!!exit` són del camí de
l'app, o sigui que amb una app que no llegeix el que queda és **`kill`** (la comanda del prompt que
tanca l'app del vidre, docs/30 §la pàgina de casa) o `reboot`.

- **`console.read_line()`** torna de seguida una promesa i la resol quan es prem Enter, amb la línia
  sense el salt. L'eco i el retrocés els fa el sistema, com qualsevol terminal.
- **Una lectura alhora.** Una segona crida mentre la primera espera dona `E_BUSY`.
- **`nil` encara no arriba mai**: no hi ha senyal de fi d'entrada a la PAL d'aquesta versió, o sigui
  que la promesa es resol amb una línia o no es resol. Quan l'app tanca, l'estat sencer se'n va.
- **La sortida d'emergència és del sistema, no de l'app**: tres ESC dins 1,5 s tanquen l'app i tornen
  el prompt encara que no estigui llegint; i una línia que digui `!!exit`, quan l'app **no** està
  dins d'un `read_line`, fa el mateix. Si està llegint, `!!exit` és una línia com qualsevol altra, i
  l'app decideix què en fa.
- **I tres ESC també aturen una ordre que espera la ràdio** (31/10). No és una app, però és una cosa
  que dura: un `provision` que espera un telèfon no podia sortir amb la tecla que tothom prova, i
  només hi havia `wifi stop`. Ara ESC ESC ESC fa el mateix que `wifi stop`: deixa la feina i torna el
  prompt.
- Una tecla de cursor o de funció arriba com a `ESC [ …`: **no compta** com un ESC de la sortida
  d'emergència.
- El terminal envia `\r\n`, i les dues meitats poden arribar separades: **el LF que segueix un CR no
  és un segon Enter** ni una línia buida que respongui la lectura següent.

```lua
console.print("escriu alguna cosa")
local line = console.read_line():await()
console.print("has dit: " .. line)
```

## `term`

**La mida d'una pàgina de text, i res que escapi** (0.190.187, l'amo: *«Encara queden coses amb ansi!
Busca per tot el codi restes d'ansi i treu-lo»*). Hi havia `term.clear`, `reset`, `color`, `move` i els
dos del cursor, i tots sis escrivien `ESC [ … m` al port: text que una persona no ha escrit, que el
registre no ha de portar i que a una canonada o a la consola del vidre és brossa. Amb ells van marxar
les constants de color, que només existien per a `term.color`.

| Crida | Notes |
|---|---|
| `term.width()` / `term.height()` | Amplada i alçada en caràcters, de `cfg/console.json`; per defecte 80×24 |

El que una app vol fer amb una pàgina de text —esborrar-la, canviar de línia, pintar un títol— ho fa
amb `console.print` i amb els espais que calgui: **el sistema no parla codis d'escapament**, i `clear`
del prompt neteja fent pujar el paper (vint-i-quatre línies buides), que és el que entén tothom.

## `time`

| Crida | Torna | Notes |
|---|---|---|
| `time.now()` | enter | Segons des de l'època (UTC) |
| `time.now_ms()` | enter | Mil·lisegons des de l'època |
| `time.mono_ms()` | enter | **Mil·lisegons des que la placa s'ha encès** (0.200.73): el rellotge que no salta i que `time.set` no mou, per a una app que ha de saber **quant fa** d'alguna cosa en una placa que no sap quina hora és. Un `time.now()` de zero vol dir que ningú no ha posat mai l'hora, i llavors `mtime` no es pot comparar amb res: aquest és l'únic número que hi queda. **Torna a començar a zero a cada arrencada**, o sigui que un valor desat al disc i més gran que el d'ara vol dir que la placa s'ha reiniciat i que d'allò no se'n pot saber res (docs/30, docs/60, docs/70) |
| `time.utc([t])` | taula `{year, month, day, hour, min, sec, wday, yday}` | El moment tal com el compta el xip, o l'`t` que se li dona |
| `time.date([t])` | taula | El mateix moment **en l'hora de la persona**: `time.utc(t)` més `time.offset()`. És el que han de llegir totes les pàgines que ensenyen una hora |
| `time.offset()` | enter | **L'offset efectiu en minuts** (0.189.130): el del mapa més seixanta si l'hora d'estiu és on. Per ensenyar-lo, i **mai** per compondre una hora a mà |
| `time.epoch(year, month, day, hour, minute)` | enter o `nil, error` | **La inversa de `time.date()`** (0.189.130): l'època d'una hora del rellotge de paret, amb l'offset efectiu restat. És la porta per posar una hora des d'una pàgina (i és el mateix que es passa a `time.set`). **Un dia que no existeix es refusa amb `E_INVAL`** (0.189.142) i no s'arrodoneix al del mes següent: el trenta-u de febrer no és el dos de març, i el febrer té vint-i-nou quan l'any és de traspàs, que es compta de la data |
| `time.tz([offset])` | enter | El desfasament **del mapa** en minuts: es llegeix sol i s'escriu amb un argument. És l'ajust, i no l'hora de ningú —per a això hi ha `time.offset()`— |
| `time.leap()` | booleà | **Si el febrer de l'any que és al rellotge té el vint-i-nou** (0.170.0, i només es pregunta des de la 0.192.57): es compta de la data amb la regla del calendari i **no s'escriu** —un any de traspàs no és un ajust—, o sigui que `time.leap(true)` és `E_INVAL` (docs/60) |
| `time.dst([on])` | booleà | **L'hora d'estiu** (0.182.0): es llegeix sola i s'escriu amb `true`/`false` o `on`/`off`. És una opció del sistema i es desa, o sigui que `time.date()` dona **el fus del mapa més seixanta minuts** quan és certa, i una rellotgeria que la canvia la fa canviar a l'instant; `time.tz()` continua dient el que diu el mapa |
| `time.week([dia])` | enter | **Quin dia comença la setmana** (0.170.0): `1` dilluns —el valor del sistema— o `7` diumenge, en el mateix compte que `wday`, i les paraules `monday`/`sunday`. `ui.month` gira les seves set columnes amb això |
| `time.format(t, fmt)` | cadena | `%Y-%m-%d %H:%M:%S` — **encara no hi és** |
| `time.parse(s, fmt)` | enter o `nil, error` | **Encara no hi és** |
| `time.set(epoch)` | enter o `nil, error` | **Escriu l'hora de la placa** (0.189.106): `epoch` són segons des de l'època en **UTC**, i torna el que el rellotge ha acceptat —el mateix número, o el que la placa ha pogut desar—. És la porta del `date <epoch>` del prompt i la que fa servir el panell d'ajustos per posar l'hora i la data (docs/60). El que hi hagi corrent no es toca: una app que necessiti mesurar durades segueix tenint `sys.time_ms()` |
| `time.sync()` ⏳ | promesa | NTP; requereix xarxa (avui hi ha `net.ntp`, que és el que fa la feina) |
| `time.caps()` | `{source, synced, wake, chip, cell}` | `source` és `"soc"`, `"rtc"` o `"none"`; `wake` és `"yes"` o `"no"` (si aquesta placa pot armar un despert per a una alarma). **`chip` i `cell` diuen quin rellotge és i si el pot portar** (0.190.153, l'amo: *«Afegeix l'informació a l'app Battery»*): `chip` és el model del xip amb pila que la placa té soldat —`"PCF8563"` a la T5 E-Paper S3 Pro, `"BM8563"` al Paper, buit on no n'hi ha cap— i **el nom el dona la placa i no el driver**, perquè els dos xips parlen els mateixos registres i no són el mateix component. `cell` és el que aquell xip diu de si mateix: `"ok"` que guarda l'hora, `"lost"` que la seva pila el va deixar (el bit VL de la lectura), `"silent"` que no contesta o que el que contesta no és una hora, i `"none"` que no hi ha xip. Una app que viu d'una alarma ho necessita: una mostra que depèn d'un rellotge sense pila només arriba mentre la placa és encesa (docs/50, docs/60) |

`time.now()` pot **saltar endavant** quan arriba una sincronització. Per mesurar durades, sempre
`sys.time_ms()`.

**Però una durada que ha de sobreviure a un reinici necessita les dues coses**: `sys.time_ms()` és la tirada d'aquesta
arrencada i no vola un reinici, i `time.now_ms()` és el moment del món i sí que el creua. El que fa una app és mesurar amb
el primer i **desar-se l'època en què va arrencar** per poder tornar a calcular quan torna: així un cronòmetre que comptava
quan la placa es va desendollar torna comptant amb la seva estona. El cas sencer, amb el fitxer i el codi, és a
**docs/45 § «5 ter · El que corre»** i a `apps/clock`.

**Avui hi ha** `time.now()`, `time.now_ms()`, `time.utc`, `time.date`, `time.offset`, `time.epoch`, `time.tz`, `time.leap`,
`time.week`, `time.dst`,
`time.set` i `time.caps()`. `format`, `parse`, `tz` amb noms de zona i `sync` encara no existeixen; l'hora la dona el
rellotge i cada u la trenca com vol (docs/60).

**Escriure l'hora és una època i prou, i l'offset el posa el sistema**: `time.set` compta en UTC i `time.epoch(y, m, d, h, min)`
és la porta que fa la resta amb l'offset efectiu, o sigui que una pàgina que ensenya l'hora d'una persona —«les nou i mitja del
matí del 16 de novembre»— dona els cinc números a `time.epoch` i passa el que torna a `time.set`. **No cal l'aritmètica del dia
civil enlloc**: era a `apps/settings` fins a la 0.189.130, i la va deixar anar quan va arribar la crida (docs/60).

### `time.utc` i `time.date`: el moment en paraules (0.125.0)

Un número no és una data, i **el calendari viu una sola vegada** en aquest sistema (`hal/civil.h` passa d'època a data i
`kernel/calendar.h` diu quin dia de la setmana és). Aquestes dues crides són la porta perquè una app no hagi de tornar a
escriure la regla dels anys de traspàs:

```lua
local t = time.date()          -- l'hora de la persona
console.print(string.format('%04d-%02d-%02d %02d:%02d', t.year, t.month, t.day, t.hour, t.min))
console.print('wday ' .. t.wday .. ' yday ' .. t.yday)
```

- **`wday` és 1 per a dilluns i 7 per a diumenge**, el mateix compte que fa la resta del sistema (docs/60), i `yday`
  comença a 1 l'u de gener.
- **`min` i no `minute`**: és el nom del camp, i una taula de vuit camps es llegeix d'un cop d'ull.
- **`time.date` i no `time.local`**: `local` és una paraula de Lua i `time.local()` ni s'analitza —la mateixa paret que
  va fer que una alarma digui `in_ms` i no `in`—, i `date` és el nom que el projecte del paper donava a aquesta crida.
- **Sense desfasament, `time.date()` és `time.utc()`**, que és la veritat d'una placa a qui ningú ha dit on viu.

### `time.tz`: quin desfasament té l'hora de la persona (0.125.0)

El rellotge del xip compta **UTC** i una persona llegeix la seva hora: l'únic número que les uneix és el desfasament, i
és un ajust del sistema (`cfg tz` a la consola diu i escriu el mateix valor, docs/60).

```lua
time.tz()          -- els minuts que l'hora local va per davant d'UTC (0 per defecte)
time.tz('+01:00')  -- el mateix que `cfg tz +01:00`, i torna 60
time.tz(90)        -- noranta minuts, o sigui +01:30
```

- **Un text que no és un desfasament es refusa amb `E_INVAL`**, i el parser és el del nucli: la consola i una app
  accepten les mateixes paraules. **Un número sol és sempre minuts** (`60` fa una hora, `-90` una hora i mitja a l'oest)
  i la forma `±HH:MM` és la que porta els dos punts: `0130` no vol dir mai una hora i mitja.
- **No hi ha taula de zones**: això és un desfasament de dos bytes i no el mapa del món, i una placa on l'hora canvia
  dues vegades l'any s'ha de dir el número nou dues vegades l'any (docs/60).
- **Els dos números són dos, i una pàgina que n'ensenya un i en desa un altre ho ha de dir** (0.189.141): `time.tz` és el
  número del mapa i `time.offset` el del vidre —una hora més quan l'estiu és marcat—, i la fila **Time zone** del panell
  d'ajustos els separa: ensenya l'efectiu i desa el del mapa menys l'hora de la casella, o sigui que acceptar el valor que ja
  és al vidre no mou el rellotge. Fins a la 0.189.140 desava el que ensenyava (docs/45, docs/60).
- **Escriure-hi el desa a l'acte** (`cfg::set_tz_minutes` → `remember_tz`): no hi ha cap «desa-ho ara» ni cap manera de
  desfer-ho, o sigui que una app que vulgui desar la tria **en tancar** ha de tenir-la a la memòria i fer la crida a
  `on_close`, no en tocar el mapa. És el que demana l'app de la zona horària (docs/90).

### `time.week`, `time.dst` i `time.leap`: el calendari d'una persona (0.170.0)

**La decisió d'un calendari que una persona tria és el primer dia de la setmana**, i l'hora d'estiu és la de l'hora.
**El dia de traspàs no es tria** (0.192.57, l'amo: *«sabem com calcular si es any de taspàs o no ho es… no cal un toggle
manual. Treu tota referencia al sistema d'aquest opció»*): a leap year is a fact of the Gregorian calendar, so `time.leap()`
**es compta de la data** i no té escriptura. Tot el que pregunta quants dies té el febrer —`ui.month`, `time.epoch` i
qualsevol pàgina— creua la mateixa regla, que viu una sola vegada a `hal::is_leap_year` (docs/50, docs/60).

```lua
time.leap()          -- cert si l'any del rellotge és de traspàs; 2026 no, 2028 sí
time.dst(true)       -- l'hora d'estiu: `time.date()` passa a ser el fus del mapa + 01:00
time.dst('off')      -- i es desa, o sigui que el proper arrencament la troba igual
time.week()          -- 1, la setmana comença en dilluns
time.week('sunday')  -- 7, i torna 7
```

- **`time.leap` no pren cap argument**: `time.leap(true)` és `E_INVAL` amb el motiu escrit, perquè el que abans era un
  ajust ara és un fet del calendari i una pàgina que el vulgui girar ha de saber que no es pot.
- **El dia de la setmana d'una data no es mou**: el 29 de febrer de 2024 cau en dijous, i el 2100 no serà de traspàs
  perquè la regla dels segles és la que és. El que una pàgina compta és **quants dies té el febrer**, i això ho diu el
  sistema.
- **`time.week` pren dilluns o diumenge i res més** (1 o 7, o les dues paraules): una setmana que comença en dimecres
  no és un calendari que una persona demani, i el que no es pot llegir del disc no s'hi escriu. Un número o una
  paraula que no siguin aquests donen `E_INVAL`.
- **Escriure-hi desa a l'acte**, com `time.tz`: no hi ha cap «desa-ho ara», o sigui que una app que vulgui desar la
  tria en tancar ha de fer la crida a `on_close`.
- **`ui.month` gira amb el primer dia**: els set noms de `weekdays` que l'app dona són **de dilluns a diumenge** i el
  sistema els gira amb l'ajust, o sigui que una app escriu una llista i el vidre ensenya la setmana que la persona ha
  triat (docs/30, docs/92).

## `cfg`: els ajustos del sistema, llegits i escrits (0.189.106)

**`cfg` és la taula d'ajustos del sistema per a una app, i és la germana d'escriure de `sys.settings()`**: el que
`sys.settings()` llegeix, `cfg` ho llegeix **i ho escriu**, i cada porta respon **el que queda dempeus** —el valor que el
sistema ha acceptat, no el que l'app ha demanat—. És el mateix camí que la comanda `cfg` del prompt, amb el mateix
analitzador i les mateixes comprovacions, i per això una pàgina d'ajustos no pot deixar el sistema en un estat que la
consola no acceptaria (docs/30, docs/70).

| Crida | Torna | Què és |
|---|---|---|
| `cfg.keyboard([id])` | cadena o `nil, error` | **El teclat de programari** (`qwerty`, `azerty`, `serial`, el que porti el build): es llegeix sol i s'escriu amb una paraula. Un id que aquest build no té és `E_INVAL` |
| `cfg.keyboards()` | taula de paraules | **Els que aquest build porta**, perquè un desplegable ofereixi els que existeixen i no una llista escrita a l'app |
| `cfg.boot([paraula])` | cadena o `nil, error` | **La imatge de l'arrencada** (`boot`, `sleep`, `poweroff`, `lowbatt`), de les que el disc té |
| `cfg.boots()` | taula de paraules | Les paraules de boot que el disc té de debò |
| `cfg.home([id])` | cadena o `nil, error` | **L'app que surt amb la placa**, amb `none` per no tenir-ne cap; un id que el disc no té és `E_INVAL` |
| `cfg.sort([on])` | booleà | **Ordenar les apps per nombre d'usos** (`cfg sort`), que és el que `home_eink` llegeix per al seu grid |
| `cfg.turn([n])` | enter | **Les instruccions de Lua que val un torn** (`cfg turn`): el número que compara el comptador de l'intèrpret, o sigui l'ajust de velocitat que mesura `luaperf` |
| `cfg.cursor([ms])` | enter | **El parpelleig del cursor** en mil·lisegons (`cfg cursor delay <ms>`) |
| `cfg.mem([kb])` | enter | **Què pot prendre l'intèrpret de la memòria extra** (0.192.94): zero —el valor de sèrie, que és `auto`— vol dir **la meitat del que la placa dona** (4 096 KB al T5S3, 2 048 al Paper) i un número són kilobytes, mai per sobre del que el xip té. Des de la 0.192.94 l'intèrpret de Lua viu **només** a la memòria extra, i aquell sostre és el que separa una app que creix del sistema que ha de continuar pintant, perquè els llenços de la pàgina són a la mateixa casa (docs/20, docs/75) |
| `cfg.freq([mhz, on])` | taula de números | **El terra i el sostre de la velocitat** (0.189.107, i dos des de la 0.190.175): sense arguments, la llista dels passos permesos en ordre (`{80, 240}`); amb un pas i un booleà, el gira i torna la llista que queda. **Els que compten són 80 i 240** —el xip es mou entre aquests dos i decideix ell les freqüències d'entremig—, o sigui que `160` és `E_INVAL` (no es pot permetre ni prohibir), igual que un gir que deixaria la placa sense cap (`cfg freq 240 off`) |
| `cfg.settings([id])` | cadena | **L'app que obre el botó dels ajustos del panell** (0.189.109): es llegeix sola i s'escriu amb un id, o amb `none` (que torna com la cadena buida). El nom el comprova el nucli: una app que aquesta placa no té no es pot desar aquí, i el panell la mira abans de demanar-la (docs/30, docs/40) |
| `cfg.lock([id])` | cadena o `nil, error` | **L'app que tapa el vidre quan el sistema es bloqueja** (0.189.150): `device_lock` de sèrie, amb `none` per no tenir-ne cap (que torna com la cadena buida). Si la tria no és l'app que ha de venir, és `E_INVAL` i el valor no es toca: **una app que no hi és seria un vidre que no es tapa mai** |
| `cfg.lock_on([on])` | booleà | **Si el bloqueig és actiu** (0.189.150, `cfg lockon on`): amb el commutador cert el sistema obre `cfg.lock` **a l'arrencada —abans de la casa—** i **al despertar d'un sleep lleuger**, i el torna a obrir quan la placa porta `cfg.lock_after` minuts sense cap contacte, cap tecla i cap byte de consola (docs/60) |
| `cfg.lock_after([minuts])` | enter | **Els minuts sense tocar res abans de bloquejar** (0.189.150, `cfg lockafter <minuts>`): cinc, deu o quinze —el de sèrie són deu— i qualsevol altre número és `E_INVAL` i no es desa, perquè és la llista que la pàgina sap ensenyar (docs/30, docs/60) |
| `cfg.sleep([on])` | booleà | **Si la placa s'adorm sola** (0.190.5, `cfg sleep on|off` i el commutador *Sleep when idle* de la pestanya Battery): cert —el de sèrie— vol dir que, quan ningú no l'ha tocada el temps de `cfg.idle` (cinc minuts de sèrie), la placa **s'apaga**: fins a la propera alarma si n'hi ha una a més de vint segons, i **fins a una tecla del dial** si la cua és buida (docs/60). Fals, la placa es queda desperta fins que algú digui el contrari, i la resposta es desa, o sigui que el pròxim boot no torna a la política del sistema. El valor que torna és el que té la política (`power::idle_sleep_allowed`), no el que la pàgina ha demanat. **Nota**: `power idle off` és el mateix interruptor però només per a aquest run; aquest és el que recorda (docs/30, docs/60) |
| `cfg.software_button([on])` | booleà | **Si el botó de sota el vidre és una tecla** (0.190.110, `cfg swbutton on\|off` i el commutador *Use software button* de la pestanya Input): **encès de sèrie** a les caixes que tenen el cercle. El que fa és convertir **el mig de la franja de baix** del vidre (vint files d'alçada des de la 0.190.288, 120 px d'ample, i la resta de la franja no és la tecla) en la segona tecla del sistema, que **fa de *back*** —el mateix camí que tres pulsacions de la tecla del dial: enrere una vista, o tancar l'app— i que no arriba mai a la pàgina; una premuda llarga és un `long` que sí que sent l'app (docs/30, docs/50) |
| `cfg.touch_adaptive([on])` | booleà | **El règim dels escombrats del vidre** (0.190.107, `cfg touchscan on\|off` i el commutador *Adaptative touch scan* de la pestanya Input): **encès de sèrie**, el vidre baixa a deu escombrats per segon quan no hi ha ningú i puja al ritme de la unitat amb un dit; apagat, es queda **al màxim mentre la placa és desperta**. **El son no hi passa**: una becaina o un son profund posen el vidre al règim que necessiten (baix o apagat), i en tornar es recupera el que la persona havia triat (docs/30, docs/50, docs/60) |
| `cfg.backlight([on])` | booleà | **Si la placa il·lumina el vidre** (0.190.106, `cfg backlight on\|off` i el commutador *Use backlight* de la pestanya System): **apagat de sèrie**, perquè una llum que ningú no ha demanat és corrent que ningú no ha demanat. Encès, la llum de la placa es queda **al nivell triat** quan no ha de dir res —els efectes i el color d'una app manen mentre duren i en acabar-s'hi torna— i una placa que no té cap llum declarada com a retroil·luminació l'accepta i no en fa res (docs/30, docs/50) |
| `cfg.backlight_level([v])` | enter | **Quanta llum** (0.190.106): el nivell del desplegable de la pestanya System, d'**u** fins al sostre de la llum de la placa (`led.caps().max`, 255 en aquesta). El zero no hi és: apagar-la és el commutador, i així el nivell triat no es perd (docs/30, docs/50) |
| `cfg.dim_when_idle([on])` | booleà | **Si la llum del vidre s'apaga quan ningú mira** (0.190.118, `cfg dimidle on\|off` i el commutador *Dim when idle* de la pestanya System, sota el nivell): **encès de sèrie**. Amb el commutador cert i *Use backlight* encès, la llum baixa a zero **al cap d'un minut** sense cap contacte, cap tecla i cap byte de consola —el comptador és el de `power::quiet_ms()`, el mateix que fa saltar el bloqueig i el son— i **el primer toc al vidre només la torna a encendre**: aquell contacte no arriba a la pàgina ni al botó de sota el vidre, perquè el que hi ha sota un vidre fosc no s'ha vist (docs/30, docs/50). El nivell triat no es toca i és el que es recupera. **Una pàgina que pinta** —un color, un efecte, una nota, la ràdio o un moment del sistema— mana més que el commutador i atura el dim mentre dura (docs/30, docs/50) |
| `cfg.breathe_while_charging([on])` | booleà | **Si el vidre respira mentre el cable carrega** (0.190.162, `cfg breathe on\|off` i el commutador *Breathe while charging* de la pestanya Battery): **encès de sèrie**. Amb el commutador cert, el nucli pregunta al carregador cada vint segons i, mentre la cel·la pren corrent, la llum del vidre fa el **respir de la casa** (`EffectKind::kBreathe`, el mateix de l'arrencada, amb el nivell que la persona va triar) i **s'atura quan el cable marxa o la cel·la diu que ja està plena**. El comptador de quietud no l'apaga: un cable és la placa dient alguna cosa. Una placa sense retroil·luminació el desa i no en fa res (docs/30, docs/50) |
| `cfg.announce_charge([on])` | booleà | **Si el vidre ensenya la imatge del cable quan s'endolla** (0.190.165, `cfg announce on\|off` i el commutador *Announce charge* de la pestanya System): **encès de sèrie**. El nucli pregunta al gauge cada dos segons i, **en el flanc** —la placa que no tenia cable i ara en té—, pinta `/res/splash/charging.png` i torna a deure la pàgina sencera, que el torn següent paga. La primera lectura d'un run només recorda com està la placa, o sigui que un despert amb el cable ja posat no és un cable que s'ha endollat, i **fins que no es desendolla no torna a sortir**: és un avís per cable i no un parpelleig per torn (docs/30, docs/50) |
| `cfg.touch_wake([on])` | booleà | **Si un dit al vidre desperta la placa d'un son profund** (0.190.16, `cfg touchwake on\|off` i el commutador *Wake on touch* de la pestanya Battery): **apagat de sèrie**, perquè sentir un dit vol dir deixar encesos el rail del panell i el controlador del tàctil tota la son —el corrent que un son profund existeix per estalviar— (docs/50, docs/60). Amb el commutador encès, la baixada **no talla el rail del panell** i arma la línia del GT911 (`GPIO36`, que el xip porta avall quan té un marc) a més de la tecla i de l'hora, que s'armen sempre. El valor que torna és **el que s'ha desat**, i una placa sense tàctil **l'accepta i no en fa res** —el paràmetre s'ignora, no es refusa (0.190.17)—. **I a la T5 E-Paper S3 Pro és la porta que estalvia més** (0.190.105): encès, el controlador es queda despert en el seu règim de menys consum —deu escombrats per segon i la línia en nivell baix— i el primer dit el torna, no el primer contacte que el xip ja tenia a dins; apagat, el controlador **s'adorm amb el xip** i la placa només torna pel BOOT o pel rellotge, que s'armen sempre (0.190.108, docs/50) |
| `cfg.uart_wake([on])` | booleà | **Si la consola pot despertar una becaina** (0.190.147, `cfg uartwake on|off` i el commutador *Wake from UART* de la pestanya Battery): **encès de sèrie**, `esp_sleep_enable_uart_wakeup(0)` arma el cable com una porta més del son lleuger, al costat del temporitzador, la tecla i el vidre —sense ell, un xip que dorm a trossos es menja el que una persona escriu al prompt—. Apagat, la becaina només la desfà una tecla o un dit, i el registre ho diu amb un avís, perquè la consola és l'única manera de parlar amb una placa sense teclat. **El son profund no l'escolta mai, ni encès ni apagat**: el camí de `SleepMode::kDeep` neteja totes les fonts abans d'armar les seves portes, o sigui que aquest commutador és de la becaina i prou (0.190.152). Una placa amb la consola al mateix USB del xip —la T5 E-Paper S3 Pro— **l'accepta i no en fa res**, i la línia de `POWER` de l'arrencada ho diu (docs/50, docs/60) |
| `cfg.nap([on])` | booleà | **Si les esperes de la placa es passen dormint** (0.190.63, `cfg nap on|off` i el commutador *Light sleep instead of wait* de la pestanya Battery): cert —el de sèrie— vol dir que cada espera prou llarga del sistema és un **son lleuger** en lloc d'una espera desperta: el torn del nucli quan no hi ha res, la tinta del vidre i el marge de la targeta abans de tallar el corrent. La RAM, l'intèrpret i la pàgina hi són en tornar (un son lleuger no és un reset) i el temporitzador del RTC el desfà, o una tecla, el dit o la consola abans d'hora. Una placa que no en sap —l'emulador, la que té el USB com a consola— **l'accepta i no en fa res** (docs/50, docs/60, docs/95) |
| `cfg.bt([on])` | booleà | **El tallafoc del Bluetooth** (1.0.16, l'amo: *«Aquests botons son tallafocs, si aquests no estàn ON, cap app pot usar els serveis»*): amb la clau tancada no s'obre **cap** de les portes de la ràdio —ni el teclat, ni el beacon, ni el servei de la bateria, ni la consola per BLE, ni el costat amfitrió— i totes contesten que no amb la línia al registre. **Si la placa s'ofereix com a teclat de Bluetooth** (0.190.180, `cfg bt on|off` i el commutador *Bluetooth keyboard* de la pestanya Input): encendre'l obre el ràdio de debò —NimBLE, BLE-only, amb el servei HID i l'aparença de teclat— i el desa a la botiga, i apagar-lo el tanca i torna els **29 544 B** de heap que ocupa (mesurats a l'ATOM el 21/11, docs/75). **Ve apagat de sèrie**, i no pel que costa sinó perquè mentre és encès el xip **no fa becaines**: un son lleuger atura els rellotges que viu el link, o sigui que `wants_the_chip_awake` tanca el pany del torn i les esperes es passen despertes. Una placa sense ràdio al build **l'accepta i no en fa res**, i `bt.available()` ho diu (docs/50, docs/60). També és un **killswitch** (1.0.18): girar-lo és d'una app d'administrador i de la persona, o sigui que una pàgina que no porta `admin` al manifest només el llegeix i la resta de crides se la juga la clau (docs/30, docs/40, docs/50) |
| `cfg.gps([on])` | booleà | **El commutador del receptor del cel** (1.0.12, `cfg gps on|off` i el botó de l'app `gps`): el mateix parell que `cfg.wifi` —una paraula desada a la botiga i el mòdul de debò—, i **el que fa que el cel segueixi viu amb la pàgina tancada**: encès, el nucli llegeix el receptor a cada torn i escriu cada posició nova a `/sd/logs/gps.log`. Apagat, el vigilant deixa de provar-ho. Una placa sense receptor **l'accepta i no en fa res**, i `sys.caps().gps` ho diu (docs/30, docs/50, docs/70). També és un **killswitch** (1.0.18): girar-lo és d'una app d'administrador i de la persona, o sigui que una pàgina que no porta `admin` al manifest només el llegeix i la resta de crides se la juga la clau (docs/30, docs/40, docs/50) |
| `cfg.wifi([on])` | booleà | **El tallafoc de la ràdio del wifi** (1.0.16: amb el pany tancat **cap feina de cap app aixeca la ràdio** i la resposta és `E_NORADIO`, no una ràdio que sembla espatllada). **El pany de la ràdio del wifi** (0.200.56, l'amo: *«L'on/off es un candau per software, la radio sempre apagada i només s'obre quan es necessari. i aquest candau es el mateix que el del panell desplegable superor de la barra»*): és **el mateix commutador que la clau del Wi-Fi del panell desplegable de la barra** i el de `cfg wifi on|off`, o sigui `cfg::set_wifi_on`, que és l'únic que hi ha. Encendre'l **aixeca la ràdio de debò**; si no arrenca, el pany **no es queda encès** i ho diu el registre. Apagar-la deixa anar el que hi hagués. **No vol dir «connectat»**: aquest sistema usa la xarxa i la deixa anar quan la feina s'acaba, i el pany diu «la ràdio pot treballar» (docs/30, docs/50, docs/75). L'app `wifi` és qui el fa servir des d'una pàgina. També és un **killswitch** (1.0.18): girar-lo és d'una app d'administrador i de la persona, o sigui que una pàgina que no porta `admin` al manifest només el llegeix i la resta de crides se la juga la clau (docs/30, docs/40, docs/50) |
| `bt.available()` | booleà | **Si aquesta placa té ràdio de Bluetooth** i el build la porta a dins (0.190.180). Una pàgina que ho pregunta no ha d'ensenyar un control que no pot fer res (docs/50) |
| `bt.connected()` | booleà | **Si hi ha un aparell connectat a l'altre cap** (0.190.180): un teclat que no ho diu envia caràcters al buit (docs/50) |
| `bt.type(<text>)` | enter | **Escriure un text a l'aparell connectat** (0.190.180), caràcter a caràcter, i la resposta és quants n'han sortit. **Zero no és un error**: vol dir que el teclat és apagat o que no hi ha ningú a l'altre cap, i el que no ha sortit no s'inventa. La taula de caràcters és la del teclat dels EUA (lletres, dígits, espai, retorn de carro, tabulador i els símbols amb Shift); un caràcter que no hi és no envia res. **I des de la 0.190.204 el `\b` és la tecla de retrocés** (Usage 0x2A), que és el que una caixa esborra quan en té un (docs/30) |
| `bt.ready([<quin>])` | booleà | **Si l'altre cap ha encès els reports** (0.190.208, l'amo: *«connecta, pero encara no envia bé sembla»*): `bt.connected()` diu que hi ha un aparell a l'altre costat; això diu que a més a més ha escrit el CCCD de la característica d'entrada, que és el que fa que una notificació hi arribi. Entre les dues coses hi ha un moment en què la placa envia i l'altre cap encara no rep res, i una pàgina que ho sap ho diu en comptes de deixar una persona escrivint al buit (docs/50). **I des de la 0.191.0 es pot preguntar un dels dos reports** (`'keyboard'` o `'mouse'`), perquè la placa els publica tots dos i l'altre cap pot haver encès el del teclat i no el del punter —una pàgina que mou un punter vol saber del ratolí i no del parell—; sense argument contesta «algun dels dos». Una paraula que no és cap de les dues és `nil, E_INVAL` (docs/30, docs/50) |
| `bt.keyboard([on])` | booleà | **Si aquesta placa escriu les tecles** (0.200.58, l'amo: *«i activar/desactivar teclat i mouse en mode dev»*): el mapa de reports que anuncia porta **els dos** des de la 0.191.0 i no canvia —un aparell que s'hi lliga el llegeix una vegada i no el torna a llegir—, o sigui que el commutador diu si la placa **escriu** per aquell costat i no si l'ha anunciat. Sense argument contesta; amb un, el deixa com es demana i contesta el que queda (docs/50) |
| `bt.mouse([on])` | booleà | **Si aquesta placa mou el punter de l'altre costat**: el mateix que `bt.keyboard` per al ratolí, i apagar-lo **deixa anar els botons abans** —un botó premut és un botó que l'altre costat no deixa anar mai— (docs/50) |
| `bt.battery([on])` | booleà o `nil, error` | **El Battery Service del costat dispositiu** (0.200.57, el `bt dev battery on\|off` del prompt): el nivell, llegible a `0x2A19` i notificat quan canvia. Encendre'l encén el costat dispositiu si cal, perquè un servei que ningú no pot veure és un commutador que no fa res (docs/50). **I si la ràdio no puja, el que torna és `nil` i una taula `E_BUSY` amb el motiu del driver** (0.200.63): `the radio did not come up (-1): the battery service has nothing to use. Internal memory before the stack: 41 000 B free` no és el mateix que un servei apagat, i una pàgina que llegeixi el `pcall` i prou dirà una mentida (vegeu la nota de sota) |
| `bt.console([on])` | booleà o `nil, error` | **La consola del sistema per BLE** (0.200.57, `bt dev console on\|off`): el Nordic UART Service, el que parlen les apps de terminal de BLE per telèfon. El que s'hi escriu és una línia del prompt i el que el sistema escriu és el que es veu al port sèrie (docs/30, docs/50). El refús és el mateix que el de la bateria: `nil` i `E_BUSY` amb les paraules del driver (0.200.63, docs/50) |

- **Una porta que refusa no llança** (0.200.63): `cfg.bt(on)`, `bt.battery(on)`, `bt.console(on)`, `bt.keyboard(on)` i
  `bt.mouse(on)` tornen **`nil` i una taula `{code, message}`** quan no poden fer el que se'ls demana —no aixequen cap error—,
  o sigui que `pcall` **no** distingeix un refús d'una resposta. La forma de llegir-les és la de tres respostes: cert, fals, o
  el motiu.

  ```lua
  local function the_answer(ok, kept, why)
    if not ok then return false, tostring(kept) end
    if kept ~= nil then return kept == true, nil end
    if type(why) == 'table' then
      return false, tostring(why.code) .. ': ' .. tostring(why.message)
    end
    return false, nil
  end
  ```

  L'app `bluetooth` llegia `pcall` com si un refús fos una excepció: `asked` era cert, el valor era `nil` i la línia deia
  «el servei és apagat» per un servei que no havia arribat a engegar-se mai. El que la persona veia era un commutador que
  tornava enrere sense dir res —*«no es pot activar Battery level ni Console»*— (docs/30, docs/50).
| `bt.host([on])` | booleà | **El costat amfitrió** (0.200.57, l'amo: *«posar-se en mode host»*): la placa deixa de ser un teclat per als altres i es posa a escoltar-ne un, i el que aquell escriu entra al prompt pel mateix camí que els bytes del cable. És el `bt host on\|off` del prompt (docs/50) |
| `bt.host_status()` | cadena | `off`, `listening`, `paired` o `connected`: una paraula i no dos booleans, perquè és el que una persona llegeix en una pàgina (docs/30) |
| `bt.host_scan([ms])` | taula | **Qui hi ha a prop** (0.200.57): una taula de `{name, rssi, hid}`, de cinc segons per defecte. **Bloqueja** el que la demana —la ràdio no pot explorar i atendre alhora—, o sigui que la pàgina ha de dir-ho abans i fer-ho al torn del bucle. `nil` quan aquest build no té el paper d'amfitrió (docs/30, docs/50) |
| `bt.host_pair(n)` | `true` o `nil, error` | **Lligar-se al número `n` de l'última exploració** i esperar que l'aparell accepti la subscripció; el vincle es desa a la botiga de la ràdio (docs/50) |
| `bt.host_reconnect()` | `true` o `nil, error` | **Tornar amb el que ja hi era**, sense explorar; `E_NONET` quan no hi ha cap vincle (docs/50) |
| `bt.host_forget()` | `true` | **Esborrar els vincles d'aquesta banda**; la meitat de l'altre costat —treure l'aparell de la seva llista— ho ha de fer una persona (docs/50) |
| `bt.name()` | cadena | **El nom amb què aquesta placa s'anuncia** (0.190.204), o sigui el que una persona busca a la llista del telèfon: `lunokOS-A1B2`, amb els dos últims bytes de l'adreça del ràdio (docs/50) |
| `bt.move(<dx>, <dy>)` | booleà o `nil, error` | **Un moviment relatiu del punter** (0.190.204), i el report de repòs va darrere del de moviment perquè el cursor es quedi quiet quan el dit s'atura. **El report en porta de −127 a 127 i el moviment més gran el parteix el sistema** (`bt::move_for_a_page`, 0.190.259): un dit que arrossega sis-cents píxels són cinc reports i no un `E_INVAL`, perquè una pàgina no ha de saber el signe d'un byte i un moviment refusat és un punter que es queda a mig camí. Fals vol dir que no hi ha ningú a l'altre cap o que aquesta placa no és un ratolí (docs/30, docs/50) |
| `bt.click([<button>])` | booleà o `nil, error` | **Un clic** (0.190.204): `'left'` si no es diu res, `'right'` o `'middle'`. Prem, espera el que un dit hi posa i deixa anar, perquè un botó premut per sempre és el que l'altre cap veu si no es deixa anar (docs/50) |
| `cfg.loglevel([paraula])` | cadena o `nil, error` | **Quantes línies vol veure una persona** (0.190.89, `cfg loglevel debug\|info\|warn\|error` i la fila *Log level* de la pestanya System): el **llindar del registre del sistema** i no un filtre de l'app, o sigui que val igual per a les línies dels conductors, per a les del nucli i per a les frases. **`debug` és el de sèrie i vol dir tot** —el que el sistema ha escrit sempre—; `info` deixa fora les línies de feina, `warn` les que només diuen el que passa i `error` només les que fallen. Baixar-lo **no esborra res del que ja hi ha** al cercle, només fa que el que ve no hi arribi. Una paraula que no és cap de les quatre és `E_INVAL` i el llindar es queda com era; el valor torna com el que el registre obeeix i **es desa** (docs/50). **I hi ha línies que no filtra** (0.190.114): la del canvi de cada ajust (`[I][NVS] cfg/<clau> = <valor>`) i la que diu que la botiga s'ha escrit a la baixada, perquè són respostes a una cosa que una persona ha fet i no traces (docs/70) |
| `cfg.idle([seconds])` | enter o `nil, error` | **Quanta quietud abans del son profund** (0.190.9, `cfg idle [5\|10\|15]` i la fila *Sleep after* de la pestanya Battery): els segons que la política espera sense cap mà a la placa abans d'apagar-la. **Tres-cents, sis-cents o nou-cents —cinc, deu o quinze minuts, els mateixos tres del pany— i res més** —un altre número és `E_INVAL` i no es desa—, el de sèrie són cinc minuts, i el que torna és el que la política llegirà al pròxim torn, no el que la pàgina ha demanat. **L'API és en segons i la comanda del prompt en minuts** (0.190.186): `cfg idle 5` i `cfg idle 300` són el mateix, perquè el que una persona diu és cinc minuts i el que escriu una app són segons (docs/30, docs/60) |

- **Les de lectura i escriptura són la mateixa crida i el valor és la resposta**: `cfg.cursor()` diu el que hi ha i
  `cfg.cursor(600)` escriu i torna el que ha quedat, o sigui que una pàgina que ensenya el que ha demanat **no pot mentir**
  ni tan sols quan el sistema refusa. És la regla de `time.tz` i `time.dst`, i la que fa que una fila d'un
  panell d'ajustos es pugui tornar a llegir després d'escriure-la (docs/45).
- **Escriure-hi desa a l'acte** al magatzem de preferències (`/cfg`), com `time.tz`: no hi ha cap «desa-ho ara».
- **El que és de l'app no hi és**: `cfg` no té ni el tema d'una pàgina ni la pestanya on era una persona. Això és la sessió
  `state` (docs/30 § «La sessió `state`»), i la línia entre les dues és la de sempre: **una preferència del sistema és de
  `cfg` i el que la persona va deixar a mitges al vidre és de `state`**.
- **L'amfitrió de Bluetooth no té API de Lua, i és a propòsit** (0.190.188): les comandes del prompt són l'única porta, perquè el
  que fan és **lligar-se a un aparell que hi ha a l'aire** —una acció d'una persona en un moment, com endollar un teclat— i una app
  que s'hi lligués sola seria una app decidint per qui té la placa a la mà. Des de la 0.190.192 els dos costats de la ràdio es diuen
  per seu: **`bt dev ...`** és el que la placa **és** (`on|off`, el punter per provar-lo: `move <dx> <dy>|click`, `beacon` per anunciar-se
  com un iBeacon en lloc d'un teclat, i `battery`/`console` per obrir el nivell de la bateria i la shell per BLE) i **`bt host ...`** el
  que **escolta**
  (`on|off|scan [segons]|pair <n>|reconnect|forget`). **El que el teclat escriu arriba a la consola com si vingués del cable** (docs/50).
- **El que encara no hi és**: la llista blanca de freqüències de la CPU, la política de miniatures, les sessions al disc, el
  NTP a l'arrencada, el paper pintat de fons, el PIN i els temps de son no són a `cfg` perquè **el nucli encara no els té
  com a ajust**: una porta que no fa res és pitjor que una porta que no hi és (docs/45 § «El panell d'ajustos»).

```
lunok> cfg
[I][CFG] /cfg on sd (asked for auto), keyboard qwerty, boot boot, tz +00:00, dst off, week monday,
         turn 20000, sort apps by usage off, cursor delay 850 ms, cpu allows 80,160,240
[I][CFG] the apps a person chose: home home_eink, settings settings, lock device_lock; the lock is off and waits 10 min
```

**I són dues línies perquè una no hi cabia** (0.189.150): a line of the registry is 192 bytes and the summary had grown past
them, o sigui que la cua —el `settings app` des de la 0.189.109 i el bloqueig des d'ara— s'escrivia i no es veia. La primera
línia és la placa i la segona les apps que una persona ha triat, que és la pestanya System del panell d'ajustos llegida en veu
alta (docs/45, docs/85).

**I `cfg camera idle [0|30|60|120|300]`** (1.1.1, docs/47): quan s'adorm el sensor de la càmera. `0` és mai i la resta són segons
de quietud; es desa a l'NVS i `camera.status().idle_ms` diu el que val. És del consola i de ningú més —una app no canvia quant de
cel·la es gasta la placa quan ella no hi és (docs/30, docs/75).

## `admin`: el paquet d'una app d'administrador (0.189.99)

**Una taula que existeix o no existeix.** El manifest diu `admin` als `permissions` i la màquina de Lua d'aquella app es fa amb la
taula `admin` a dins; qualsevol altra app no la té, i `admin` és `nil` —no una taula que refusa, no una crida que torna
`E_PERM`—, perquè la diferència entre «no pots» i «no hi ha res aquí» és el que fa que una pàgina no pugui anar provant el
sistema a veure què contesta (docs/40). **No és un permís que es demani en marxa**: es llegeix amb el manifest, abans que
l'app corregui cap línia, i una app copiada a la targeta se l'emporta a ella.

| Crida | Torna | Què fa |
|---|---|---|
| `admin.LockScreen([on])` | booleà o `nil, error` | **La barra del sistema fora i la clau girada**: sense argument diu si la pantalla és bloquejada; amb `true` tanca i amb `false` obre, i sempre torna el que hi ha ara |
| `admin.triple_tap_close([on])` | booleà o `nil, error` | **Els tres tocs del vidre, cedits a la pàgina** (0.189.101): sense argument diu si els tres tocs tanquen l'app; amb `true` el sistema se'ls queda i amb `false` queden per a la pàgina, que els llegeix amb `touch.gesture()` com un `triple`. Sempre torna el que hi ha ara |
| `admin.uninstall(id)` | `{files, bytes, alarms, sessions}` o `nil, error` | **Esborra una app de `/apps`** (0.189.157): la carpeta amb tot el que hi ha a dins, les alarmes que hagi deixat a la cua del sistema i la seva memòria cau de sessions. **No toca `/data/<id>` ni `/cfg/<id>`** —les dades i els ajustos són de la persona i no de l'app— i refusa l'app que ho demana (una app no s'esborra a si mateixa mentre corre) i un `id` buit |
| `admin.forget_cache(id)` | `{blocks, files, bytes}` o `nil, error` | **La memòria cau d'una app, fora** (0.189.157): els blocs de sessió de la memòria i els fitxers de `/session/<id>`, que és el que fa `sessions destroy <id>` des del prompt. Ni la carpeta, ni les dades, ni els ajustos no es toquen |
| `admin.install(id)` | promesa de `{files, folders, bytes}`, o una taula d'error | **Instal·lar una app del dipòsit amb la cadena del sistema** (0.200.9): `admin.install(id)` és exactament `repo install id` —el llistat de l'API de GitHub, les carpetes fins al fons, `res/shots` que no viatja, la carpeta de feina, el nom pres d'una vegada amb el `.old` que torna la de abans si l'última passa falla i el `manifest.json` que diu que allò és una app— i la pàgina només l'espera: la crida torna una promesa que es desfà amb els números del que ha arribat o amb `E_INSTALL` i el motiu. **La cadena és la del nucli i no n'hi ha cap segona a la botiga**, o sigui que el que fa `repo install` i el que fa el botó d'instal·lar no es poden desdir. Una alhora (`E_BUSY`), i una pàgina no s'instal·la a si mateixa mentre corre (docs/30, docs/41) |
| `admin.space_of(id, ground)` | `{files, folders, bytes, blocks}` o `nil, error` | **El que una app ocupa fora de la seva carpeta** (0.189.160): `ground` és `"data"` (`/data/<id>`), `"cfg"` (`/cfg/<id>`) o `"cache"` (els blocs i els fitxers de `/session/<id>`). La carpeta de l'app la llegeix qualsevol app —`/apps/<id>` és públic (docs/70)—, i aquests tres terrenys són d'ella i de ningú més: el terreny dels fitxers els refusa, i una pàgina que els recorregués a mà llegiria zero. Un terreny que no existeix és `nil`; una carpeta que l'app no ha escrit mai és zero i no un error |

- **I la pàgina del pany és la primera de la placa** (0.189.159, l'amo: *«El Lock del arranc falla al acabar amb el device_lock no
  arrenca home… Es veu com s'arrenca home i després lock i al acabar lock no torna a home. A l'arrencada fes: està habilitat el
  lock? existeix lock? → Arrencar lock → En acabar arrencar Home (si existeix)»*): l'arrencada mira **el commutador** i **si l'app
  que `cfg lock` nomena és al disc**, i si ho són arrenca el pany i **no arrenca la casa**; quan el pany s'obre és ell qui demana
  la pàgina del començament (`device_lock` llegeix `cfg home` i fa `app.run`, que és el desig que el nucli executa al final del
  torn i que tanca la pàgina que el va demanar). Sense commutador, sense app o amb una app que no hi és, la casa arrenca com
  sempre. Una app que torna d'una sessió —una placa que s'ha adormit dins d'una pàgina— **no es trepitja**: el pany hi va a sobre i
  la pàgina torna quan s'obre (docs/30, docs/40, docs/60).
- **Què és una pantalla bloquejada.** És el vidre sencer —el de `ui.full_screen(true)`: la barra no hi és, la vista és el
  panell i l'app rep `on_resize`— **amb les portes de tornada tancades**. La targeta del sistema, la que té la creu que
  tanca l'app de sota, s'obre amb un gest cap avall **des de la barra**, o sigui que sense barra no hi ha targeta, i per tant
  no hi ha manera de tancar l'app que hi ha darrere (docs/50).
- **I és un pany i no un desig**: els tres tocs que tornen el vidre sencer a qualsevol altra app **no fan res** mentre dura
  —i no es prenen de la cua, o sigui que l'app els veu i una pantalla de bloqueig pot comptar-los— i un
  `ui.full_screen(false)` és refusat amb **`E_PERM`** (`the screen is locked by an administrator`), que és el codi que la
  taula d'errors té per a un permís que el manifest no dona. L'única manera de tornar la barra és aquesta crida amb `false`.
- **I el pany marxa amb l'app**: una app que s'acaba —per ella mateixa, per tres premudes de la tecla o per un error— torna
  el vidre i el pany amb ell. Una placa que es quedés sense barra i sense pàgina és una placa que ningú no pot fer servir, i
  el sistema no deixa que una pàgina la hi deixi (docs/50).
- **Els tres tocs tanquen l'app del davant, i per això es poden demanar** (0.189.101, l'amo: *«Desactiva els 3 tocs perque el
  sistema no li envii app.exit()»*): el gest és del sistema —el pren de la cua abans que la pàgina el llegeixi, perquè sigui
  la sortida de tota app— i una pantalla de bloqueig que compta els tocs per obrir-se es trobava que el tercer toc tancava
  l'app en lloc d'obrir-la. `admin.triple_tap_close(false)` **deixa el gest a la cua**: la pàgina el llegeix amb
  `touch.gesture()` (un `triple`, o tres `tap` si la mà va lenta), el sistema no tanca res, i **el camí de tornada és el que
  la pàgina dibuixi**. Les tres premudes de la tecla del mig **no** es toquen: són una altra carretera i són la vàlvula que
  deixa una placa amb una pàgina que no s'obre bé a l'abast d'una persona.
- **I la pàgina nova no els hereta**: com el pany, els tres tocs tornen al sistema quan l'app s'acaba (docs/50).
- **I quant ocupa, dit pel sistema** (0.189.160, l'amo: *«A l'app Aplication Info no surt mai el tamany de caché, sempre diu 0B 0
  files»*): `admin.space_of` és la germana de `admin.forget_cache` per a una pàgina de fitxes —els comptes surten del mateix
  recorregut (`session::each` i `vfs::measure`) i per això el que la fitxa diu i el que el botó se n'emporta no es poden
  contradir—, i existeix perquè `/data/<id>`, `/cfg/<id>` i `/session/<id>` són d'una app i el terreny dels fitxers no deixa que
  cap altra els llegeixi (docs/70).
- **Què se'n va amb una app esborrada, i què es queda** (0.189.157): `admin.uninstall(id)` esborra **la carpeta, les
  alarmes i la memòria cau**; `/data/<id>` i `/cfg/<id>` es queden. La raó és qui és l'amo de cada cosa: la carpeta és de
  l'app i marxa amb ella, l'alarma d'una app que ja no hi és només serviria per despertar la placa per a una pàgina que no
  pot córrer —i el sistema la descarta quan venç, però millor no tenir-la armada (docs/60)—, i la memòria cau és una còpia
  del que l'app ja sap tornar a fer; en canvi les dades són el que una persona va escriure i els ajustos són els seus
  (docs/70).
- **I el llistat de les apps se n'assabenta**: cada esborrada apuja la generació de la llista, que és el número amb què el
  launcher sap que la seva graella ha canviat (docs/40).
- **I L'ADMINISTRADOR CAMINA EL DISC** (0.190.257, l'amo: *«reaprofitar "admin": true, el paquet de l'administrador»*): the
  manifest key that gives this table **also widens the door of the filesystem**, and it is the one exception of the model of
  grounds (docs/70). An administrator's `fs.list`, `fs.stat`, `fs.read`, `fs.write`, `fs.mkdir`, `fs.remove`, `fs.measure`,
  `fs.remove_all`, `fs.rename`, `fs.space` and `fs.open` reach **every mount of the tree** —`/littlefs`, `/sd`, `/data`, `/cfg`, `/apps`, `/res`, `/fonts`,
  `/session`— read and write, and `/cfg` and `/res` are the ones of the tree and not its own room. It is the prompt's
  authority, and it exists because **a file manager that cannot see the files is not a file manager**: the page that walks the
  disk is the one that changes it, and the two halves are the same page. Nothing else changes: `/nvs` is the system's
  bookkeeping and its row of the mount table is read-only, so it is read and never written, and `/rtc` and `/fram` are raw
  memories whose format the writer decides —which is what the mount table already says—. A key that is read with the app and
  before its machine exists, like every other power of this table: an app copied to the card carries its own answer
  (docs/30, docs/40, docs/70).
- **El que no fa**: no dona cap accés al maquinari i no salta cap límit de memòria. **Els permisos de fitxers sí que els
  amplia**, i només ell: la taula `admin` i la porta ampla del disc són la mateixa clau del manifest, i la resta d'apps es
  queden amb el seu terreny (docs/30, docs/70).

```lua
-- **Una pàgina que ensenya les apps i les pot esborrar** (és el que fa `appinfo`): les alarmes d'una app es compten amb el
-- nom que `alarm.list()` dona, i la baixa diu què se n'ha endut el sistema.
local taken, why = admin.uninstall('battery')
if taken == nil then
  console.print('no s\'ha pogut esborrar: ' .. tostring(why and why.message))
else
  console.print(string.format('%d fitxer(s), %d B, %d alarma(es), %d sessió(ns)', taken.files, taken.bytes,
                              taken.alarms, taken.sessions))
end

-- Una app d'administrador que vol que no es pugui sortir de la seva pàgina, i que els tres tocs que l'obren siguin seus
-- (és el que fa `device_lock`).
admin.LockScreen(true)
admin.triple_tap_close(false)     -- el sistema no tancarà aquesta app amb tres tocs
ui.clear(15)
-- ... la pàgina, amb el candau com a control (`focusable = true` i `on_click`) ...
while true do
  if unlock_wanted then           -- el compte el porta `on_click`, i la porta es creua des d'aquí
    admin.LockScreen(false)       -- la barra torna, i el sistema la torna a deixar treure a qui la demani
    app.exit()                    -- es pot fer des d'aquí o des del ganxo del control: el tancament el compleix el
                                  -- nucli quan el ganxo ha tornat (0.192.49, docs/30, docs/90)
  end
  local gesture = touch.gesture()
  while gesture do gesture = touch.gesture() end
  sys.delay(20):await()
end
```

## La pàgina d'una app que s'ha mort (0.189.162, el botó des de la 0.190.1)

**Un error d'una app acaba al vidre i no només al registre.** L'amo: *«Si peta una app, que menys que saber el perqué amb la
pantalla i els dits. Un modal amb el missatge d'error? vull detalls del perqué una app peta»*. Quan una app s'acaba amb un error
—una línia que peta al primer torn, o un error entre dos torns— el sistema pinta el vidre sencer amb:

- **el nom de l'app**, amb el títol del manifest;
- **el missatge que el intèrpret ha dit**, amb el fitxer i la línia (`[string "app.lua"]:2: attempt to index a nil value (local
  'nothing')`) —el tros es diu pel nom del fitxer i no pel camí del disc, que és una cosa que una persona ha de llegir dues
  vegades—;
- **el rastre de les crides** (`stack traceback`), que és el que diu **des d'on** s'ha cridat el que ha petat;
- i **un botó `Dismiss`** a baix, que és l'única cosa que treu la pàgina del vidre (0.190.1).

**I espera el botó i prou** (0.190.1, l'amo: *«el modal ... ha de tenir un botó "Dismiss" i fins que no es polsi no se surt de l'app.
Ara per algun motiu no dona temps a llegir el missatge, ja que Home torna a arrencar-se de cop»*). Abans qualsevol toc al vidre la
treia —i el dit que havia fet petar l'app encara era a la cua quan la pàgina es pintava, o sigui que la pàgina podia marxar amb la mà
que l'havia causada— i a més es tancava sola al cap de **trenta segons**, que és menys del que costa llegir un rastre. Ara:

- **un toc o una premsa llarga dins del botó** és la resposta; un toc al mig del missatge, un arrossegament o un toc a la barra del
  sistema **no** ho són (`app_error::it_is_an_answer`, que és la mateixa porta que fa servir l'espera);
- **no hi ha temps límit**: el número de la pàgina és **zero**, que vol dir esperar tant com calgui, i només un cas de la suite li
  posa un número curt perquè una suite amb una pàgina que no marxa no s'acaba mai (docs/80);
- **una tecla** treu la pàgina només en una placa que no té dit, que si no es quedaria sense cap porta (docs/50).

**I això té un preu, que és el de tota pàgina que espera**: mentre és al vidre, el torn del nucli és **seu**, o sigui que les alarmes
no es lliuren fins que es polsa el botó. És el que l'amo va demanar —una pàgina d'error que s'ha de llegir— i és el motiu pel qual la
pàgina només existeix per a l'app **del vidre**: una finestra d'alarma que peta no la pinta mai, perquè `run_window` diu el seu motiu
i segueix (docs/50, docs/60).

**I el botó és un botó, no un dibuix** (0.190.4, l'amo: *«El botó dismiss no es un botó, es un dibuix, PERQUE?»*). Un `ui.button`
d'aquest sistema és **un control d'una app**: viu en una ranura del canvas de l'app, el dibuixa el seu `ui.present` i respon amb el seu
`on_click` dins del torn de l'app — i aquesta pàgina existeix justament perquè l'app ja no hi és (la vista de l'app que se'n va es
buida sencera, controls inclosos, `ui::give_back_the_glass`). El que sí que ha de ser és **una tecla del sistema**, amb el dibuix de
totes: la caixa és l'ombra, la cara va aixecada quatre píxels del fons de la caixa —els quatre que queden a la vista són l'ombra on
s'enfonsa—, la cara porta un marc d'un píxel i **el dit la gira sencera**: cara de tinta i paraula de paper (`paint_the_button`, la
regla de `ui`'s de sempre, docs/90). I **respon abans que el dit s'aixequi**: la pàgina mira el dit a cada volta de la seva espera i
pinta la tecla premuda mentre hi és a sobre, amb una `a2` del requadre del botó i no de la pàgina —un botó que no diu res fins que el
dit marxa és el dibuix d'un botó— (docs/50, docs/80).

**I el dit anava quaranta-vuit píxels per sota del botó** (0.190.4, trobat fent això mateix). La pàgina es pinta **sobre el vidre
sencer** (`display::surface`, 540x960 a la Paper) i els dits que el nucli lliura —els punts de `touch::points` i el punt de cada
gest— vénen en el marc de la **vista** de l'app, que és la pàgina que queda per sota de la barra del sistema (aleshores 540x912 a 0,48; des de la 0.190.287
540x892, que la franja de baix en pren vint):
`turn_frame` els treu el desplaçament de la vista. Comparar-los era comparar dues mides diferents, o sigui que el `Dismiss` responia a
un dit que queia a la barra de baix i no al que es veu —el cas de la suite que hi posa el dit va ser el que ho va dir—. Ara la pàgina
demana `touch::on_the_glass` abans de preguntar res: el camí de tornada de `turn_frame`, que és el desplaçament de la vista sumat al
punt (docs/50, docs/90).

**I el vidre d'un despert per una alarma no es toca** (0.190.19): mentre el run és un despert per una alarma amb ningú al davant, tota
pintada es queda a la memòria i no arriba al panell (`display::set_the_glass_asleep`), i la imatge que hi ha al vidre és la que va deixar
el son. L'app que demana el primer pla —un `raise`— és la qui l'encén, i llavors la seva pàgina es deu sencera (docs/50, docs/60).
**La pàgina d'una app que s'ha mort tampoc no es pinta** en un run així: el perquè va al log, que és l'únic lector que hi ha quan no hi
ha ningú davant del vidre.

**I el host es mira mentre s'espera** (0.190.3, l'amo: *«es veu l'error al log i després l'emulator es penja "program" is not
responding»*). El torn del nucli és **el que mira la finestra de l'emulador** —els seus esdeveniments, el dit sobre el vidre, els
quadres d'una pintada— i aquesta pàgina atura aquell torn: la finestra va deixar de respondre al gestor de finestres, el ratolí ja no
arribava al vidre i el `Dismiss` que és l'única porta de la pàgina no es podia polsar mai. Ara la pàgina demana **una mirada al host**
a cada volta de la seva espera (`pal::pump`, docs/85), i la resposta d'aquella mirada és la segona porta: **una persona que tanca la
finestra és una persona que vol que el run s'acabi**, i la pàgina el deixa anar en lloc d'esperar un botó que ja no és enlloc. En una
placa no hi ha res a mirar i el ganxo no fa res (docs/50).

El text és el mateix que el registre i la consola han rebut (`luabind::last_error_text`), o sigui que la pàgina i el log no es poden
contradir. **I el text es demana i no és estàtic** (0.190.8): el bloc creix mentre el missatge i el rastre no hi caben, es torna quan
una app comença, i **es demana cada cop més petit —fins a trenta-dos bytes— si la placa no en té ni per a ell** (0.190.14), perquè
l'error que més interessa llegir és justament el que diu que no hi ha memòria. Si ni així no hi ha ni un byte, la pàgina diu
`(the interpreter said nothing)` i la consola i el registre tenen el text sencer (docs/75). Una placa sense vidre no pinta res i segueix com sempre (docs/50, docs/85).

**I es pot provocar**: l'app `brokenapp` —*Broken App Test*— té set botons i cada un peta d'una manera diferent (indexar un `nil`,
cridar un global que no és funció, un `error` amb missatge, un `error` amb taula, dues taules comparades, una recursió sense fi i una
cadena que no cap a la memòria). **El botó no peta**: un error dins d'un `on_click` el recull el
ganxo del sistema i l'app seguiria com si res —la mateixa carretera que va fer que `app.exit()` dins d'un ganxo no tanqui l'app
(0.189.101)—, o sigui que el botó deixa un desig i **el torn de la pàgina** és el que es trenca (docs/30, docs/40, docs/90).

## `alarm`

Les alarmes **no guarden funcions de Lua**. Guarden un identificador i un payload, i quan vencen el
sistema crida `on_alarm(id, payload, meta)` de l'app propietària. Això és el que permet que
sobrevisquin a un reinici i a la destrucció de la VM.

| Crida | Torna | Notes |
|---|---|---|
| `alarm.at(spec)` | enter (id) i, **si ja hi era, `true`** | `spec` = `{on=època}` o `{in_ms=ms}`, més **`payload`** (obligatori), `repeat`, `raise`, `persist` |
| `alarm.after(ms, payload)` | enter (id) | Drecera: alarma d'un sol cop, i **el payload també hi és obligatori** |
| `alarm.cancel(id)` | booleà | |
| `alarm.list()` | taula | `{id, on, repeat, persist, raise, app}` de cada alarma — **`app` és de qui és** (0.189.157), que és el que una pàgina d'apps compta abans d'esborrar-ne una |
| `alarm.caps()` | `{max, min_period_ms, wake, keeper}` | `max` alarmes simultànies; `wake` diu si la placa pot despertar-se sola (`"yes"`/`"no"`); **`keeper` diu on ha quedat el despertar** (0.189.149): `"chip"` és el rellotge amb pila de la placa (la BM8563 de la Paper), `"timer"` és el comptador del SoC i `"none"` és que no hi ha res armat |

Camps de `spec`:

- **`on`**: l'hora **en segons d'època** (el que torna `time.now()`, no mil·lisegons), o bé **`in_ms`** per a una espera
  relativa. N'hi ha prou amb un dels dos, i `in_ms` té un terra de cent mil·lisegons. **Una data del calendari es demana amb
  `time.epoch(year, month, day, hour, minute)`**, que porta la zona i l'hora d'estiu de la placa, i una hora relativa amb
  `in_ms` o la drecera `alarm.after(ms)`.
- **`payload`: el que l'app rebrà quan l'alarma soni, i no és opcional** (0.190.7, l'amo: *«tota alarma porta un payload que
  se li dona a l'app quan reb l'alarma»*). Una cadena o un número fins que hi hagi un codificador JSON; una alarma sense
  payload es refusa amb `E_INVAL`, perquè el payload és **l'única cosa que l'app sabrà del que ha sonat**: quan el ganxo corre
  la pàgina pot ser una finestra o un `raise` que l'ha oberta de zero, i allà no hi ha cap variable de l'app que ho recordi
  (docs/60).
- `repeat`: `nil` (un cop), un número (segons) o `"daily"`.
- `raise`: si és `true`, quan venç l'app passa a primer pla.
- `persist`: si és `true`, sobreviu a un reinici. Per defecte `true` si `repeat` hi és.

**I les tres vores del contracte** (0.189.156, l'amo: *«les apps han de poder posar alarmes, tant temportizades … com a una
hora:minut dia/mes/any»*):

- **una època en el passat no es refusa**: la placa no té rellotge de paret, no hi ha manera de saber si la persona vol dir
  «ahir» o «d'aquí a dotze mesos», o sigui que l'alarma venç de seguida i arriba amb `meta.late_ms` —el mateix camí que una
  alarma desada que ha sobreviscut a un tall de corrent—, i el registre diu què ha passat;
- **una hora absoluta sense rellotge és `E_INVAL`**: una placa que no sap quina hora és no pot col·locar cap data (una
  `in_ms`, en canvi, no necessita saber res);
- **i una hora llunyana s'arma en tandes**: el xip del rellotge compta fines a 255 minuts i la seva alarma de rellotge va al
  minut, o sigui que una espera d'un dia o més no hi cap d'una tirada: la placa es desperta **abans d'hora**, no troba res a
  la cua, desa l'hora i torna a adormir-se amb la resta, sense obrir l'app (docs/60).

`meta` que rep `on_alarm` és `{late_ms, missed}`: quant tard s'ha entregat i quantes repeticions
s'han perdut mentre el sistema era apagat. **I una repetició perduda del tot pot no arribar** (0.190.62): una alarma que ha
perdut períodes sencers i que **no demana el primer pla** (`raise` fals) es re-arma en silenci quan la placa torna —el
registre diu quantes voltes s'ha perdut— perquè obrir la pàgina d'una app per una mostra que val el mateix d'aquí a deu minuts
no és el que ningú ha demanat; l'app la pren quan s'obre. Una alarma amb `raise` (una del `Clock`, un avís d'una persona)
s'entrega igualment (docs/60).

**Una promesa que ja hi és no es torna a armar** (0.189.172, l'amo: *«les alarmes de les apps es multipliquen, fes que el
sistema pugui avisar a l'app de que ja te una alarma amb aquesta configuració. L'app podrà decidir si esborrar-la i crear-ne
una de nova o no fer res»*). `alarm.at` torna **dos valors**: l'id de l'alarma que queda a la cua amb aquella configuració i
`true` quan ja hi era i no s'ha afegit res.

```lua
local id, same = alarm.at{ in_ms = 600000, payload = 'sample', ["repeat"] = 600, persist = true }
if same then
  -- **Dues maneres, i les tria l'app**: la promesa de sis-cents segons que ja compta, o una de nova amb la vella esborrada.
  if wanted_a_fresh_one then
    alarm.cancel(id)
    id = alarm.at{ in_ms = 600000, payload = 'sample', ["repeat"] = 600, persist = true }
  end
end
```

- **Què vol dir «la mateixa configuració»**: el `payload`, el `repeat`, el `raise` i el `persist`. **Una alarma que es
  repeteix no té hora pròpia** —torna a la cua a la seva ocurrència següent— i per això el seu període i el seu payload són
  tota la configuració; una d'un sol cop és la seva hora, i es compara **al segon**, perquè dues crides que demanen el mateix
  instant amb mig segon de diferència són la mateixa promesa i no dues.
- **Una app que només llegeix el primer valor no ha de fer res**: continua rebent un id vàlid i la seva alarma no es
  duplica. Les que ja hi ha (la `battery`, el `meteo`, el `clock`, l'`agenda`) funcionen igual que abans.
- **El sistema deixa la línia al registre**: `[I][ALARM] meteo already has #2 with this configuration: nothing added`.
- **I `alarm.cancel` només esborra les pròpies**: una app que buidi la cua mirant `alarm.list()` **ha de filtrar per
  `app`**, o s'emporta els avisos de les altres i les altres els tornen a armar a la càrrega següent —que és la meitat de la
  multiplicació que aquesta crida ve a aturar—.

**Tot el que passa amb una alarma surt al registre** (0.189.149, l'amo: *«Vull que quan una app afegeixi, tregui o rebi una
alarma surti al log»*). Són línies del sistema i no de l'app, i per tant una app no ha de fer res per tenir-les —però sí que
les ha de saber llegir, perquè expliquen per què una alarma no ha sonat:

```
[I][ALARM] zzalarm adds #2; 2 of 8, the nearest is #2 (zzalarm) in 3 s
[I][ALARM]   #2 zzalarm: in 3 s, at 19:13:30, payload text 4 B
[I][ALARM]   #1 battery: in 378 s, at 19:19:44, repeats every 600 s, persist, payload text 6 B
[I][ALARM] #2 armed on the clock chip for 19:13:30 on 2015-11-15 (3 s from now)
[I][ALARM] #2 fired for zzalarm, 0 ms late, 1 left in the queue
[I][ALARM] zzalarm cancels #3; 2 of 8, the nearest is #2 (zzalarm) in 3 s
```

- **la primera línia diu qui l'ha posada, quin id té, quantes n'hi ha i quina és la més propera**, i després **una línia per
  alarma** en l'ordre en què sonaran: el que li falta, l'hora de la persona (o res, si la placa no té hora), si es repeteix,
  si es desa, si puja l'app i quin payload porta;
- **`armed on ...` diu el dispositiu**: el xip del rellotge quan la placa en té (és el que arriba amb el corrent tallat), el
  temporitzador del SoC quan no, i **`kept by the turn of the loop` quan la placa no es pot despertar de cap manera** —una
  alarma així només sona amb la placa desperta, i abans no ho deia enlloc—;
- **`fired for ...` surt sempre**, també quan l'app és al davant i el seu `on_alarm` respon: és el cas que no deixava cap
  línia i el que fa que una alarma que no sona es pugui distingir d'una que sona i no es veu;
- **una baixa que no es pot fer també es diu** (`cannot cancel #3: it is not one of its alarms`), que és el motiu i no el
  silenci d'un `false`.

I **`alarm` al prompt** mostra la mateixa cua quan la persona la vol mirar, amb una línia més que només el prompt pot donar:
`wake: the clock chip` —o `wake: the RTC timer of the SoC` o `wake: nothing armed`—, perquè on és el despertar és del
rellotge de la placa i no de la cua (0.189.149, docs/50, docs/60).

**Avui hi ha** `alarm.at`, `alarm.after`, `alarm.cancel`, `alarm.list`, `alarm.caps`, `on_alarm` i
`console.is_foreground()`. Cinc coses que l'app ha de saber:

- **`in_ms` i no `in`**: `in` és una paraula reservada de Lua i una taula escrita `{in = 1000}` ni
  tan sols s'analitza (`unexpected symbol near 'in'`, mesurat el 31/10). La forma antiga
  `{["in"] = 1000}` encara funciona, però el nom bo és `in_ms`, com a `power.sleep`.
- **I `a.repeat` tampoc no es pot escriure**: el camp que torna `alarm.list()` s'anomena `repeat` i
  és una paraula reservada, o sigui que es llegeix `a["repeat"]`.
- **El payload és una cadena o un número, i sempre n'hi ha d'haver un.** Una taula dona `E_INVAL` fins que hi hagi un
  codificador JSON; dir-ho és millor que tornar una cosa diferent de la que es va desar. I una alarma sense payload també és
  `E_INVAL` (0.190.7): és l'única cosa que el ganxo sabrà del que ha sonat, i una alarma que no diu res és un despertar
  sense feina.
- **`on_alarm` no pot esperar**: es crida entre dos torns de l'app, quan la coroutine de l'app està
  suspesa, i no des de dins. Una crida a `await` allà dona error.
- Dins d'una **finestra** (l'app no estava carregada), el que l'app escriu va al prompt del primer
  pla: encara no hi ha una consola separada per a la finestra.

**Si l'app arma alarmes al seu chunk principal, ho ha de fer només al davant.** Una finestra
executa l'entry per carregar l'app, i després crida `on_alarm`: sense el guard, cada finestra arma
una alarma nova i el sistema es crida a si mateix per sempre. Provat a la placa i a l'emulador
(30/10), i és el que fa l'app d'exemple `clock`:

```lua
function on_alarm(id, payload, meta) ... end
if not console.is_foreground() then return end   -- dins una finestra, res més
```

Les tres crides d'una alarma, una a una: `alarm.list()` és la **cua del sistema** —quantes n'hi caben,
quines hi ha i en quin ordre, i cancel·lar-ne una del mig—; `alarm.after(ms)` arma un temporitzador que
demostra que l'app suspesa no atura el nucli; i una alarma **persistent i amb `raise`** és la que fa que
el sistema apagui la placa i la torni a encendre amb el rellotge (docs/60). `app.exit()` a dins d'un
`on_alarm` és el cas complet: l'app arma l'alarma, marxa i torna per la finestra d'alarma quan l'hora
arriba.

**`persist` sí que hi és**: una alarma persistent es desa a la NVS amb l'**època a dins** (el
monòton torna a començar a cada arrencada), i en arrencar les vençudes es disparen amb el seu
`late_ms`. Sense època no s'escriu res, perquè una hora relativa no vol dir res després d'un
reinici (docs/60).

**Una alarma per a un dia i una hora, sencera** (0.189.156): the whole road an app has to walk —la data, el que es desa, la
finestra i el que el ganxo fa— and not one of the three calls on its own. `time.epoch` porta la zona i l'estiu, `persist` la
fa sobreviure a un tall, `raise` la fa sonar a la pàgina, i el ganxo llegeix el que ha de reescriure **abans** d'escriure-hi,
perquè una finestra no ha llegit res:

```lua
local armed = {}   -- els ids que ha posat aquesta pàgina i què volen dir

-- **La data de la persona, no la de la màquina**: time.epoch rep l'hora local i en torna l'època.
local function arm_a_date(year, month, day, hour, minute, payload)
  local on, why = time.epoch(year, month, day, hour, minute)
  if on == nil then
    return nil, (why and why.message) or 'this board has no hour: a date cannot be placed'
  end
  local ok, id = pcall(alarm.at, { on = on, raise = true, persist = true, payload = payload })
  if not ok or type(id) ~= 'number' then
    return nil, tostring(ok and id or (id and id.code) or 'the queue said no')
  end
  armed[id] = payload
  return id
end

-- **El ganxo no pot esperar**: es crida entre dos torns i la VM mor tot seguit. El que hagi de llegir del disc ho llegeix
-- aquí, i el que hagi d'escriure ho escriu aquí (docs/30, docs/60).
function on_alarm(id, payload, meta)
  if not read_the_log_once() then return end          -- una finestra arrenca amb la memòria buida
  note_that_it_rang(id, payload, meta.late_ms, meta.missed)
  armed[id] = nil
  if meta.missed > 0 then
    console.print(string.format('it was missed %d time(s) while the board was off', meta.missed))
  end
end

-- **Dins una finestra, res més**: l'entry corre per carregar l'app i aleshores arriba on_alarm; si el chunk d'aquí sota
-- armés una alarma, el sistema es cridaria a si mateix per sempre.
if not console.is_foreground() then return end
build_the_page()
local id, why = arm_a_date(2026, 12, 24, 7, 30, 'presents')
if id == nil then console.print('no alarm: ' .. why) end
```

I **una alarma només la pot treure qui l'ha posada** (`alarm.cancel(id)` respon `false` per a les de les altres apps), perquè
la cua és de tot el sistema i no d'una app (docs/60).

## `tick`

**El rellotge d'una app mentres la placa és desperta** (0.192.60, l'amo: *«M'agradaría que l'app Stats rebés una crida cada minut,
però només si la placa està desperta. No vull que vaigi a l'RTC i desperti la placa. Una crida periódica, demanada per l'app i que
el sistema cridi sempre que estigui despert (deixant-ho de fer si cau en sleeep, i tornant quan es desperta) No li diguem alarm
(pero funciona igual, fent una crida a l'app lua)»*). **No és una alarma** encara que comparteixi la cua amb elles: una alarma és
una promesa que el sistema guarda per a una app que no hi és —la desa a la NVS, arma el rellotge del xip i obre la pàgina o una
finestra quan toca—, i un tick és **una passa de l'app mentres algú té la placa encesa**. Les tres diferències són les tres coses que
un tick no fa: **no arma mai el despertar** (una app que en demana un cada minut no fa sonar el xip del rellotge ni un cop), **no es
desa** (la NVS no s'escriu a cada volta, i el tick viu el que viu la placa encesa) i **no compta les voltes perdudes** (una placa que
ha dormit mitja hora no ha perdut cap tick, perquè no era per a ningú).

| Crida | Torna | Notes |
|---|---|---|
| `tick.every(segons, payload[, opcions])` | enter (id) i, **si ja hi era, `true`** | El període **mínim és de cinc segons**; `payload` és opcional (una cadena o un número, com a les alarmes); `opcions` = `{raise = true}` |
| `tick.cancel(id)` | booleà | Només els de la pròpia app, com `alarm.cancel` |
| `tick.list()` | taula | `{id, period, payload, raise}` dels ticks **d'aquesta app** — la cua sencera és `alarm.list()` |
| `tick.caps()` | `{max, min_period_ms, wake}` | `max` és el mateix sostre que el de les alarmes (comparteixen cua); **`wake` és sempre `false`**, i és l'única promesa de l'API |

**I una app té un tick, no una col·lecció** (0.192.63, l'amo: *«També em preocupa el contrari… es repeteixen els ticks a la cua?
Només un tick per app. Si una app en demana unaltre, s'esborra l'anterior i es fa la que acaben de demanar»*). La cua és de vuit
entrades per a tot el sistema i una pàgina que canvia el ritme no demana dos rellotges: `tick.every` **esborra els ticks de la
pròpia app abans d'afegir-hi el nou** i ho diu al registre (`stats asks for another tick and its 1 old one(s) go`). L'única
excepció és la mateixa configuració, que torna el mateix `id` i un `true` i no toca res —si no fos així, una pàgina que demana el
seu rellotge a cada arrencada no el veuria córrer mai—. **El que és d'una altra app no es toca mai**: els ticks dels altres hi
són igual abans i després.

**El ganxo és `on_tick(payload, meta)`** i no `on_alarm`: una pàgina que rep les dues coses les ha de poder distingir pel nom del
ganxo i no per un camp. `meta` porta `id` (el que va tornar `tick.every`), `period_ms` i `late_ms`; **no hi ha `missed`**, per la
raó de dalt. Com tots els ganxos, corre entre dos torns amb la coroutine de l'app suspesa, o sigui que **no pot esperar**.

**I el ganxo pot dir què n'ha fet** (0.192.65, l'amo: *«Veig el tick, pero no la crida a l'app :-? … Com puc saber si s'estàn fent
les lectures o si s'estàn guardant o que»*): tornar `false` vol dir «no hi havia res a fer amb aquesta», i qualsevol altra cosa
—inclòs no tornar res, que és el que fan les apps escrites abans d'això— vol dir que sí. La resposta es diu al registre, a nivell
de detall, just després de la línia del tick: `[D][TICK] #4 for stats: the app had nothing to add` o `… the app answered it`. És
l'única manera que té una persona des de fora de saber què ha fet l'app amb la crida: la línia `fired for` només diu que la cua l'hi
ha donat, i quan el ganxo no hi és o l'app no és al davant el registre ja té una línia pròpia.

**I per defecte un tick no obre res** (l'amo: *«Però només si l'app demana primer plà. Per defecte no obre finestra.»*): si l'app
no és al davant, la volta es descarta amb una línia al registre (`#4 for stats is dropped: the app is not in front, and a tick does
not open a window`) i prou —obrir una finestra cada minut seria apartar la pàgina de la persona per tornar-la a posar—. L'única
manera que un tick toqui la pàgina d'una altra app és demanar-ho amb `raise`, i aleshores va pel mateix camí que el `raise` d'una
alarma.

```lua
-- **Una mostra cada minut mentres la placa és encesa** (el que fa `apps/stats` amb la pestanya Load): el tick no desperta
-- la placa i, si la pàgina no és al davant, la volta es perd i no passa res.
local tick_id = nil

local function arm_the_tick()
  local ok, id = pcall(tick.every, 60, 'sample')
  if ok and type(id) == 'number' then tick_id = id end
end

function on_tick(payload, meta)
  -- Amb la pestanya de les gràfiques al vidre el bucle ja en pren una cada deu segons: el tick és per a quan la pàgina mira una
  -- altra cosa.
  if load_chart ~= nil then return false end
  return take_a_sample()
end

arm_the_tick()
```

**I el rellotge no marxa amb la pàgina** (0.192.69, l'amo: *«la crida "tick" desapareix quan l'app es tanca?… si es així de que
serveix?… La idea del tick es que continui durant tota la sessió fins reiniciar o apagar»*). El tick és de l'app i de la sessió:
si una app el cancel·la a `on_close`, el que té és un rellotge que només val mentre la pàgina és al vidre —i allà el bucle de la
pàgina ja gira molt més de pressa—, o sigui que **no es cancel·la en tancar**. Es queda a la cua fins que la placa s'apaga o es
reinicia (no s'escriu enlloc i no arma el xip del rellotge), i quan la pàgina torna a obrir-se la mateixa configuració li torna
**el mateix id**: la cadència no es reinicia mai.

**I amb la pàgina tancada la crida es fa igual** (0.192.70, l'amo: *«es fa una crida a l'app, com es fa amb les alarmes.»*): si
l'app no té l'intèrpret, la pàgina que hi ha al vidre **s'aparta**, l'app s'obre en una **finestra**, el ganxo corre i la pàgina
torna com la va deixar la persona —el camí d'una alarma de fons, amb les seves línies dites amb l'etiqueta `[TICK]`—. El que el
ganxo escrigui a la seva caché de sessió **baixa al disc en tancar-se la finestra**, o sigui que una mostra presa en una finestra
és una mostra que hi és quan la pàgina torna. El preu és el d'una finestra: en aquest vidre, un repintat de la pàgina que s'havia
apartat (una desena de centenars de mil·lisegons de tinta), i per això un període de deu segons no és el que vol ningú.

Les línies del registre porten **`[TICK]`** i no `[ALARM]`, perquè la cua és una i el que hi ha dins no és el mateix:
`[I][TICK] stats ticks every 60 s as #4, only while it is in front`, `[I][TICK] #4 fired for stats, 1 ms late, repeating, 3 left in
the queue` i `[I][TICK] stats cancels #4`. **`alarm` al prompt i la campana de la barra no hi compten**: la campana és per a les
alarmes que vindran al vidre (`raise`), i un tick no hi ve.

## `hand`: la lletra escrita a mà (0.192.71)

**El teclat que aprèn la mà d'aquesta persona** (l'amo: *«Has de crear un nou teclat per software: "Handwrite" … L'usuari fa el
traç lletra a lletra i el teclat va donant el caràcter. Com ho fa? amb perceptrons per reconeixer el caràcter … Aquest teclat
necessita una app d' entrenament»*). El model viu al nucli perquè la banda del teclat és del nucli: la mateixa taula el llegeix
l'app que l'entrena i la banda que escriu sobre la pàgina, i el que s'aprèn en una sessió és el que fa servir l'altra sense
reiniciar res (docs/90).

| Crida | Torna | Notes |
|---|---|---|
| `hand.caps()` | taula | `{grid = 12, cells = 144, levels = 3, far, near, margin, candidates = 3, capacity, zone_h = 228, zones = {'letters', 'symbols'}}` (les dues zones són dos models, i quin es llig ho diu el botó `abc`/`123` del peu de la banda; el paper, en canvi, és un de sol des de la 1.1.65): la quadrícula és la del model des de la 1.1.54 i **`zone_h` és l'alçada de la superfície de la banda**, que és la que ha de fer el paper d'una pàgina que ensenya (el lloc i la mida es compten en vuitens d'ella i dos papers de dues alçades no es poden comparar) |
| `hand.grid(strokes [, w, h] \| [, x, y, w, h])` | taula o `nil, error` | El dibuix posat a la quadrícula: `{cells = '012…', strokes, aspect, inked, winding}`, amb **una xifra de 0 a 2 per cel·la** (cent quaranta-quatre des de la 1.1.54: la quadrícula és de 12×12). **`winding`** (1.1.78) és quant ha girat el camí, en octants de volta i sense signe —una `o` en fa set o vuit, una `c` sis, una `s` tres i una ratlla cap—, i és el que separa dos caràcters que tenen la mateixa tinta. I —quan es diu el camp on s'ha dibuixat— també `{at_x, at_y, size}` en vuitens del camp |
| `hand.add(zona, caràcter, strokes [, camp])` | booleà | Una mostra nova amb la seva etiqueta. Fals vol dir que ja hi era o que el bloc és ple |
| `hand.guess(zona, strokes [, camp])` | taula o `nil, error` | `{text, distance, confident, count, candidates = {{text, distance}, …}}`; `E_NOTFOUND` quan cap caràcter és a prop |
| `hand.count(zona, caràcter)` | enter | Quantes mostres té aquell caràcter —el que fa que una pàgina digui «`e`: 2 de 5»— |
| `hand.save(zona)` / `hand.load(zona)` / `hand.forget(zona)` | — / enter / — | El fitxer de `/data/handwrite` i la memòria del model; `load` torna quantes mostres ha trobat |

**Un dibuix és una llista de traços i cada traç una llista de punts**, escrits `{x = , y = }` o `{x, y}` com vulgui l'app: un sol
traç també s'accepta com una llista de punts i prou. El caràcter és **un byte** —aquest sistema escriu els accents en un byte, com
la resta del text— i una zona que no és `letters` o `symbols` es refusa amb `E_INVAL`.

**La quadrícula és 7×7 i de tres nivells** (0 res, 1 el traç hi passa una vegada, 2 hi passa dues o hi gira). El que la
quadrícula **no pot dir** viatja amb ella i compta a la distància: el nombre de traços (que és el que separa una `i` d'una `l`), la
proporció del requadre (el que separa `-`, `|` i `o`) i **la direcció de cada traç** (1.1.47). El requadre s'escala **pel seu costat
més llarg** i es centra, o sigui que un traç prim no s'estira mai.

**La direcció del traç és el terç del requadre on el dit ha començat i on ha aixecat**, per a cada traç i en l'ordre en què s'han
fet: tres terços i no set cel·les, perquè la mateixa lletra una mica més avall ha de seguir essent la mateixa. És el que separa dos
caràcters que fan **el mateix dibuix** —una `n` i una `u`, un `6` i un `9`, una `b` i una `d`—, i compta a la distància amb un pes
de quatre per terç de diferència: un `6` i un `9` queden a setze i dues lletres diferents a vint-i-cinc o més (l'amo: *«el
Handrwrite ha de guardar també la direcció del traç, així serà més fàcil detectar el caràcter correcte»*; docs/30, docs/90).

**Qui decideix si s'escriu o es pregunta** són tres números, i es poden llegir a `caps` perquè una pàgina no els endevini: un
candidat més lluny de `far` no és cap caràcter del model; el primer, si és a menys de `near` i treu `margin` al segon, s'escriu
sol; i la resta són la tira de tres candidats. **El toc d'un candidat és una mostra nova**: la persona acaba de dir quina lletra
era, i el model aprèn amb l'ús (l'amo: *«l'usuari personalitzarà el seu traços, necessitem quelcom que aprengui»*).

**Per què comparar i no un perceptró**: amb tres o cinc exemples per caràcter —el que una persona dibuixa d'una tirada— el que
guanya és comparar amb els exemples mateixos, que aprèn a l'instant i no necessita cap passada d'entrenament; un classificador
lineal sobre un grapat de cel·les és un pla per lletra, i `c` i `e` no estan separats per cap pla que aguanti el traç de demà. El
model és **k veïns més propers** sobre les mateixes mostres, amb una distancia que compta cel·les, traços, proporció i la
direcció de cada traç, i el dia que hi hagi centenars d'exemples el que caldrà afegir és el cap lineal, no canviar això.

```lua
-- **El que fa l'app d'entrenament després dels 1,2 segons** (docs/45): el dibuix es converteix en quadrícula, es veu i s'aprèn.
local grid = hand.grid(strokes, 420, 280)    -- el que el model veu, per ensenyar-lo: el paper és 420x280
if grid ~= nil then
  hand.add('letters', 'a', strokes, 420, 280)      -- la lletra que la persona ha dit
  local answer = hand.guess('letters', strokes, 420, 280)
  if answer ~= nil and not answer.confident then
    show_the_candidates(answer.candidates)   -- i el toc d'un d'ells és una mostra nova
  end
end
```

## `gps`: el cel que la placa mira (0.192.63)

**El receptor GNSS de la placa** —una T5S3 en porta un de soldat, un `MIA-M10Q` o un `L76K` segons la tirada— i el que en diu, amb les
dues portes que el governen: engegar-lo i apagar-lo, i **si el rellotge se'l creu**. La taula `gps` **només existeix a la placa que mira
el cel**, com la del `lora`, o sigui que una app ho pregunta a `sys.caps().gps` abans de dibuixar res (docs/30, docs/50).

| Crida | Torna | Notes |
|---|---|---|
| `gps.caps()` | taula o `nil, error` | `{chip, baud, powered, last_error}`: el nom del mòdul (`"MIA-M10Q"`, `"L76K"` o `"unknown"` mentres no hagi contestat), els bauds als quals ha contestat i si el rail és encès |
| `gps.on()` / `gps.off()` | `true` o `nil, error` | **El tallafoc del panell** des de la 1.0.16: són `cfg::set_gps_on`, o sigui el mateix commutador desat que la clau `GPS` del panell, el botó de l'app i `cfg gps on|off`, i contesten el que queda. Una pàgina **no pot encendre el receptor per sota de la clau**: amb la clau tancada `gps.info()` i `gps.sky()` no donen res i `gps.caps().powered` és fals (docs/30, docs/50). **I des de la 1.0.18 només les gira una app d'administrador**: són el killswitch del panell, i una altra pàgina rep `E_PERM` i el que fa és mirar-lo (`gps.info`, `gps.sky`) (docs/30, docs/50) |
| `gps.info()` | taula | **Tot el que el receptor diu**: `fix` (si hi ha posició), `quality` (0 cap, 1 GPS, 2 DGPS, 4 RTK fix, 5 RTK flotant, 6 estimada), `lat`/`lon` en graus i `lat_e7`/`lon_e7` com els dona el receptor, `altitude` i `geoid` en metres, `speed` en m/s, `course` en graus i `course_name` (`N`, `NE`…), `satellites_used`/`satellites_seen`, `hdop`/`vdop`/`pdop`, `time` (`{valid, year…hundredths}`, **UTC**), `sentences`, `bad_sentences`, `powered` i —quan el sistema se l'ha cregut— `synced_ms` (quants mil·lisegons fa) i `shift_ms` (quant es va moure el rellotge) |
| `gps.sky()` | taula | Els satèl·lits de l'últim GSV: `{id, elevation, azimuth, snr, used}` de cada un, que és el que es dibuixa en un mapa del cel |

- **Per què es llegeix a cada volta**: aquesta placa **no té la línia d'interrupció del mòdul connectada** —el pinmap del fabricant
  només hi porta la UART— o sigui que el nucli fa `gps::poll()` a cada torn i la pàgina només decideix quan dibuixa (docs/50).
- **Qui creu l'hora**: `cfg.gps_sync()` (el commutador de Settings→Clock i `cfg gpssync on|off` al prompt). Encès, una data bona posa
  **l'època del rellotge —que el HAL desa també a la RTC del xip— i la zona horària amb la longitud**, perquè el NMEA no porta cap zona
  i el sol sí: la longitud arrodonida a l'hora és el que es desa, i el registre ho diu (`[I][GPS] the clock is the sky's: …` i
  `and the hour of the person is the sun's: longitude …`). **No es toca res si el rellotge ja hi era a menys de dos segons** ni més
  d'un cop per minut (docs/30, docs/60).
- **I al prompt**: `gps` diu el mòdul, si és encès, la posició o per què no n'hi ha, el cel, l'hora del satèl·lit i quan s'ha cregut el
  rellotge; `gps on` i `gps off` són les dues portes (docs/30).
- **El receptor que segueix encès** (1.0.12, l'amo: *«Fer que el GPS pugui seguir funcionant en segon plà … un botó com el del
  bluetooth i wifi es el camí»*): `cfg.gps([on])` és el commutador **desat** del receptor —el mateix que `cfg gps on|off` i que el botó
  de l'app `gps`— i és el germà de `cfg.wifi`: encendre'l engega el mòdul de debò i apagar-lo el deixa anar, i la paraula queda a la
  botiga (`cfg/gps`). **Encès vol dir que el sistema llegeix el cel a cada torn i escriu cada posició nova al registre de la targeta
  sense que cap app ho demani** —el registre era la porta d'una app i ara és del sistema (docs/70)—, i és el que encén la mira del GPS
  a la barra (que s'apaga si el mòdul només és encès pel rellotge del cel: la mira diu **en ús** i no **amb corrent**, docs/50). Un mòdul que no contesta de seguida **no desfà la tria**: el vigilant de `gps` el torna a provar amb una espera que dobla
  fins a vuit minuts, i la icona de la barra ensenya el mòdul de debò i no la paraula (docs/30, docs/50).

## `epub`

**Un llibre del disc, un capítol seu i una pàgina del capítol pintada en un canvas** (7/11, 0.132.0). És la
porta del lector: el motor —el zip, el tokenitzador i el paginador— és del sistema i l'app només demana pàgines.

| Crida | Què fa |
|---|---|
| `epub.open(path)` | obre el llibre d'un camí absolut (`/littlefs/epub/x.epub`); `true`, o `nil` i el motiu |
| `epub.entries()` | quantes entrades té el llibre |
| `epub.name(i)` | el nom de l'entrada `i` (comptant des d'u) |
| `epub.first_chapter()` | el nom del primer fitxer que sembla un capítol |
| `epub.chapter(name)` | **infla** aquest capítol i en diu quants bytes té |
| `epub.read(name)` | **una fitxa petita del llibre sencera** (`META-INF/container.xml`, l'OPF, l'índex, un full d'estil): els bytes, o `nil` i el motiu (0.142.0). El bloc és del llibre —es demana la primera vegada i fa 64 KB— i la porta en fa una còpia a una cadena de Lua |
| `epub.picture(canvas, name)` | **una foto del llibre al canvas, pel seu nom sencer dins del llibre** (`OEBPS/img/cover.png`) i **centrada**: `true`, o `nil` i el motiu (0.144.0). És la portada: el nom ja ve resolt de l'OPF i no d'un capítol, i **la foto conserva el seu paper** (no s'inverteix a la pàgina fosca; docs/46, C7 i C9) |
| `epub.thumbnail(name[, max])` | **el cau del llibre, escrit al costat del llibre** (0.146.0): la foto `name` escalada a `max` píxels pel costat més llarg (`64` si no es diu, i 256 com a sostre) i desada com un `ICS1` en un fitxer amagat amb el nom del llibre a dins, `.<fitxer del llibre>.cache.ics` (`/epub/.la-vaca-cega.epub.cache.ics`). Torna `true` quan el cau hi és —escrit ara, ja hi era o no hi ha espai per a ell— i `nil` i el motiu quan la foto no es pot llegir. **L'escriu el sistema perquè una app no escriu al costat del llibre** (docs/46, C11), **no el reescriu si ja hi és** i **pregunta l'espai abans d'escalar**; llegeix el cau qui vulgui, perquè és una foto d'aquest sistema |
| `epub.font(name)` | **la lletra que porta el llibre** (0.150.0, docs/46 D6): l'entrada `name` del zip —un TrueType, un OpenType o un **WOFF**, que el nucli obre taula per taula— convertida en una **cara**, que és el mateix objecte que torna `ui.load_font` (`font:release()`, i es dona a `epub.page` com `face` o `title_face`). **Les tres cares d'una app són tres per a les dues portes**: una cara de llibre pren un dels tres llocs. `nil` i el motiu quan el llibre no porta aquell fitxer, quan és un **WOFF2** (és Brotli, i aquest sistema no en té) o quan la cara no es pot llegir |
| `epub.page(canvas, from, opts)` | maqueta una pàgina des del byte `from` i **la pinta en aquell canvas**; torna `next, ended, used, has_picture, overlap`. **El cinquè és de la 1.1.48** (docs/46 C20): amb `overlap = n` a `opts`, el byte de la primera paraula de les últimes `n` línies de la pàgina —el que fa que la pàgina següent comenci dues línies abans i el fil d'un paràgraf no es perdi—, o `-1` quan no se n'ha demanat cap (o sigui que una app que no el demana no ha de canviar res) |
| `epub.anchor(capítol, nom)` | **el byte on és un nom del capítol** (1.1.48, docs/46 C14): el `id="cap3"` d'una etiqueta o l'`<a name="nota7">`, amb el byte del seu `<`, que és on ha de començar la pàgina que hi salta. `nil` i `E_NOTFOUND` quan el capítol o el nom no hi són. El capítol s'infla i es camina una vegada, o sigui que la resposta arriba en un torn i no cal cap taula |
| `epub.word(x, y)` | **la paraula de la pàgina composta sota un punt** (1.1.48): `{at, after, text, x, y, w, h}`, amb els bytes de la paraula i el de la següent —o sigui que la tria d'una paraula és `[at, after)` i la de tres és `[primera.at, última.after)`— i la seva caixa. Les coordenades són **del paper de la pàgina** i no de la vista; `nil` i `E_NOTFOUND` quan allà no hi ha cap paraula |
| `epub.mark(canvas, from, to[, nivell])` | **la ratlla d'una anotació** (1.1.48, docs/46 C17): dos píxels de tinta —o de paper, si `nivell` és 15, que és el que una pàgina fosca necessita— **a sota de cada paraula de la pàgina composta que cau dins del tros `[from, to)`**, i no una ratlla recta d'una banda a l'altra: les paraules d'una línia tenen els seus forats i la ratlla els respecta, i una paraula amb cua (`p`, `g`) no la travessa. Torna cert quan hi havia alguna paraula del tros en aquesta pàgina —fals vol dir que la marca és en una altra, i llavors no s'ha pintat res— |
| `epub.text_of(from, to)` | **les paraules del capítol d'un tros** (1.1.48, docs/46 C17): els bytes `from..to` amb les etiquetes fora i els espais entre les paraules posats per aquest sistema, que és el que es desa amb una anotació i el que la llista del llibre ensenya. Torna una cadena (buida si el tros no té paraules) i el capítol ha de ser obert |
| `epub.close()` | tanca el llibre i torna la memòria |

`opts` és `{face, title_face, small_face, scale, title_scale, small_scale, indent, measure, dark, overlap}`, i cada camp té un
valor per defecte (la cara del sistema i els passos d'una pàgina de llibre). Les cares són **l'objecte que torna
`ui.load_font`**, no un número. `measure = true` maqueta i no pinta (per comptar o per anar enrere), i **`dark = true`**
(0.137.0) pinta **la mateixa pàgina amb la tinta i el paper canviats**: el mateix text als mateixos llocs, la tinta
blanca i el paper negre —que és el que l'app ha de deixar al canvas amb `cv:clear(0)`— i **les planxes invertides en
copiar-les** (docs/46, C9).

**La posició de lectura és un byte dins del capítol** i no un número de pàgina: `epub.page` torna `next`, que
és el byte on comença la pàgina següent. Un lector desa `(capítol, byte)`. Quan `ended` és cert el capítol
s'ha acabat.

Hi ha **un sol llibre obert** al sistema: el capítol és mig megabyte de memòria extra i el lector és un. Per
això el mòdul fa de llibre i no cal cap objecte amb metataula ni `__gc`: `open` tanca el que hi hagués.

El que el lector **no** fa: ni el CSS, ni columnes, ni partició de paraules, ni text vertical (docs/46, A2). Les
imatges **sí** que es descodifiquen des de la 0.133.0 i es pinten a la pàgina. **L'OPF no el llegeix el sistema**: el
llegeix l'app amb `epub.entries`, `epub.name` i `epub.read`, i **l'ordre dels capítols és el del `spine` del llibre**, no el dels noms dels fitxers (0.142.0, docs/46 C2).

## `qr`
| Crida | Torna | Notes |
|---|---|---|
| `qr.encode(text[, nivell[, mode]])` | taula o `nil, error` | `nivell`: `"l"`, `"m"` (per defecte), `"q"`, `"h"`; `mode`: `"auto"` (per defecte), `"numeric"`, `"alnum"`, `"byte"`. **Des de la 0.190.202 els quatre kilobytes on es dibuixa el símbol es demanen per a aquesta crida i es tornen en sortir** —de `pal::extra_memory()`, o sigui de la PSRAM quan la placa en té—, i el que pot passar és que no hi hagi lloc: això és `nil, E_NOMEM` i l'app no ha de fer res més que no dibuixar el codi (docs/75) |
| `qr.caps()` | taula | `{max_version=20, max_side=97, limit=4096, levels="lmqh"}` |

`qr.encode` torna `{side, version, mask, level, mode, modules}`:

- **`modules`** és una cadena de `side × side` caràcters `'0'` i `'1'`, fila a fila: el mòdul (0,0) és
  el primer caràcter. Una taula de taules costaria una reserva per mòdul, i això en un heap de 64 KB
  no s'aguanta (docs/75).
- **`mode`** és el que s'ha fet servir de debò: `"auto"` tria el més dens que hi càpiga (els números
  van a 10 bits per cada tres xifres, l'alfanumèric a 11 per cada dos caràcters, el byte a 8 per
  caràcter). Un mode forçat que no pot portar el text dona `E_INVAL` en comptes de canviar-se tot sol.
- **`level`** és el nivell de correcció real (quant de símbol es pot embrutar i seguir llegint). Amb
  més nivell, símbol més gran per al mateix text.
- **El límit d'una app és de 4 096 mòduls** (`limit`, un símbol de 64×64, versió 11): més que això no
  hi cap al sostre de la VM i es respon `E_TOOBIG`. El **sistema** no té aquest límit de 4 096: pot
  dibuixar fins a la versió 20 (97×97).
- El text ha de ser UTF-8/bytes; el mode **kanji no hi és** (necessita una conversió a Shift-JIS que
  aquest projecte encara no té) i no s'inventa: si mai cal, serà una crida més.

## `json`

| Crida | Torna | Notes |
|---|---|---|
| `json.get_string(text, clau)` | cadena o `nil` | Tradueix `\n`, `\t`, `\r`, `\"` i `\\` |
| `json.get_int(text, clau)` | enter o `nil` | Només nombres sense part decimal |

**No hi ha `json.decode`**: construir l'arbre d'un document costa RAM, i el sistema llegeix manifests
de quatre claus sense arbre (docs/75). Si una app necessita un arbre, es parla i es mira el número
abans, com tot el que creix.

## `rle`

**El comprimidor del sistema, com `zip` ho és per a un contenidor** (0.189.6): una *run-length* de bytes, que és
el que una caché d'icones —nibbles de paper amb una marca fosca al mig— demana. Viu a `lib/rle`, no té cap reserva
de memòria i la fa servir qui vulgui, el nucli inclòs (docs/75).

| Crida | Torna | Notes |
|---|---|---|
| `rle.pack(text)` | cadena o `nil, error` | El text comprimit: **`R`, `L`, `E` i la mida que descomprimeix** (set bytes) i després les tirades. `""` per a un text buit; `E_NOMEM` si no hi ha lloc pel bloc temporal |
| `rle.unpack(text)` | cadena o `nil, error` | El text sencer, o `E_INVAL` si el que s'ha llegit no és un stream de tirades o està tallat. **La mida es demana abans de descomprimir**, o sigui que un stream que menteix no arriba a fer mitja imatge |

- **El format és PackBits**, el que un byte de control diu tot sol: un control de `0..127` és una **tirada literal**
  de `control + 1` bytes que venen tal com són, i un de `128..255` és una **repetició** del byte següent `257 - control`
  vegades (de dues a cent vint-i-nou). Una tirada de tres bytes iguals o més és una repetició i la resta és literal,
  o sigui que el pitjor cas creix **un byte cada cent vint-i-vuit** (`rle::packed_capacity`). El mateix `RLE` que
  llegeixen els BMP de Windows, però amb capçalera pròpia perquè un blob d'aquesta casa es pugui reconèixer.
- **`rle` no és un `zip`**: `lib/inflate` descomprimeix deflate i el fa servir el `.epub`, el `.woff` i el PNG; una
  caché d'icones no val una finestra de trenta-dos kilobytes d'història i una taula de Huffman, i una imatge de paper
  és exactament el que una run-length fa bé. **El descompressor d'imatge no en tenia cap per aprofitar**: el lector
  de BMP **refusa el RLE** del format (`kUnsupported`, `lib/img/src/bmp.cpp`) i el PNG no en té —és deflate—, o sigui
  que `lib/rle` és el que faltava i no el que ja hi era (docs/30, docs/75).
- **El bloc temporal és de la memòria extra i es dóna abans de tornar**: el que es comprimeix és de la mida de la
  caché, i un bloc demanat i tornat dins la mateixa crida no és cap reserva que quedi (docs/75).

## `camera`: el sensor de la imatge (1.1.0)

Només hi és a la placa que en té —`sys.caps().camera` ho diu abans—, i la llista de comandaments és **la mateixa taula** que la de
`/control/` del servei web (docs/47). Permís `camera`, maquinari `camera`.

| Crida | Resposta |
|---|---|
| `camera.caps()` | `{camera = true, sensor = "OV3660"}` |
| `camera.begin{size = "svga", quality = 12}` | obre el sensor (les mides: `qqvga`, `qvga`, `vga`, `svga`, `xga`, `uxga`) |
| `camera.ready()` | si el sensor és obert |
| `camera.set("hmirror", 1)` | un comandament pel nom, amb el seu rang; `nil, {code = "E_RANGE"}` si no hi cap |
| `camera.get("quality")` | el valor que té |
| `camera.flash(true)` | el LED de la placa, que aquí és el flaix |
| `camera.sleep()` | l'adorm ara (torna sol al cap de seixanta segons sense ús) |
| `camera.status()` | `{camera, ready, open, asleep, size, quality, pictures, idle_ms}` |

**El fotograma no té porta a Lua a posta**: un JPEG de cent kilobytes en una string és el forat que va matar el Paint amb la
captura d'un dibuix. Qui el vol és el servei web, que l'envia des de la PSRAM sense copiar-lo (docs/47, docs/75).

## `web`: el que aquesta placa escolta (1.1.0)

Permís `web`, servei `net_web`. Sense la pila, la taula no existeix i `web.start` no es pot ni anomenar.

| Crida | Resposta |
|---|---|
| `web.start{port = 443, key = <clau>}` | `{port, tls, fingerprint}` o `nil, {code = "E_WEB"}` |
| `web.stop()`, `web.status()` | aturar i saber com va (`on, port, tls, fingerprint, requests, pictures, refused, bytes_out`) |
| `web.key()`, `web.rotate_key()` | la clau que té i una de nova |
| `web.route("GET", "/la_meva", fn)` | **una pàgina de l'app**: `fn` rep `{method, path, query, client}` i torna `{status, type, body}` |
| `web.poll()` | el torn de l'app: contesta les peticions aparcades. Sense aquesta crida, les rutes de l'app donen 503 |

**El camí el parteix el servidor**: `query` arriba sencera (`key=…&size=vga`) i `hal::web_query`/`web_field` la llegeixen. El cos de
la resposta es copia quan `web.poll()` torna, o sigui que **4 KB és el màxim d'una pàgina de l'app** (docs/47).

## `mdns`: el nom d'aquesta placa a la xarxa (1.1.0, a tota banda amb ràdio des de la 1.1.9)

Permís `mdns`, servei `net_mdns`. **Hi és a totes les bandes que tenen wifi** (1.1.9, l'amo: *«MDNS PER TOTES LES PLAQUES QUE
TINGUIN WIFI»*): el que decideix si una banda el porta és `-DLUNOK_MDNS=1` al seu entorn i que el component
`espressif/mdns` hi sigui, i una placa amb ràdio que no s'anunciï és una placa que les altres no poden trobar.

| Crida | Resposta |
|---|---|
| `mdns.start([nom])` | anuncia aquesta placa; sense nom, el de `sys.name()` |
| `mdns.service("_lunokcam", "_tcp", 443, {kind = "camera"})` | un servei amb el seu TXT (**vuit parells com a molt**, des de la 1.1.7; abans quatre, i el que la càmera deia de si mateixa es perdia pel camí). **`key` es refusa** |
| `mdns.find("_lunokcam", "_tcp", 1500)` | `{{name, host, port, address, txt}, …}`: qui hi ha. **`address` és la IPv4 que ha vingut amb la resposta** (1.2.2), i és el que una URL vol: `host` pot ser un nom sense el `.local` que el resoledor no sap resoldre, i `getaddrinfo` amb això torna `202` | **No cal haver-se anunciat abans** (1.1.10): si la pila de l'mDNS encara no és encesa, la pregunta la puja amb el nom de la placa i **sense cap servei a dins** — qui només vol veure-hi no ha d'anunciar res, però sense la pila `mdns_query_ptr` no pot ni enviar la pregunta, i això era fer que una app que només pregunta rebés un refús que es veia com una casa buida de càmeres | **`txt` és una sola cadena** `clau=valor;clau=valor` (i el que hi cap són tres-cents vint bytes, que és el que fa que la petjada del certificat d'una càmera hi càpiga) |
| `mdns.stop()` | deixa d'anunciar |

## `net`

| Crida | Torna | Notes |
|---|---|---|
| `net.caps()` | taula | `{wifi, http, tls, prov}`: un bit només és cert si la placa ho té de debò |
| `net.connect(ssid[, pass[, ms]])` | **promesa** | Es resol amb `true` quan la xarxa és a dalt; 20 000 ms per defecte. **No toca la llista de xarxes desades**: una clau que s'hi dona s'usa per a aquesta connexió i prou, i qui la vulgui desada ha de passar per `net.add` —una pàgina que deixa corregir la clau d'una xarxa de la llista i crida `net.connect` fa que funcioni ara i torni a fallar demà, que és el que l'app `wifi` va haver d'arreglar a la 0.200.59 (docs/30, docs/50)— |
| `net.provision([pop[, servei[, ms]]])` | **promesa** | Obre l'AP de provisioning i es resol quan la placa **és a la xarxa**; 180 000 ms per defecte |
| `net.provisioned()` | booleà | La placa ja té una xarxa desada |
| `net.ntp([servidor[, ms]])` | **promesa** | Posa el rellotge amb un servidor de temps (`pool.ntp.org` per defecte) i es resol `true` quan el rellotge ja hi és. **No** deixa la ràdio encesa: la resposta és una hora, no una connexió. **Des de la 0.174.0 la promesa es resol de debò en una app**: fins llavors el pont no la desava on la xarxa la busca i un `net.ntp():await()` esperava per sempre, mentre la comanda `ntp` de la consola contestava (trobat pel cas de l'app `tz`, docs/85) |
| `net.add(ssid[, pass[, ms]])` | **promesa** | Desa la xarxa a la placa **i s'hi connecta**, sense cap app al mig |
**Tot passa per una cua.** `net.connect`, `net.scan`, `net.add`, `net.provision`, `net.forget`,
`net.ntp` i `net.connect_stored` no fan res de seguida: entren en una **cua de peticions** del nucli,
que en fa **una alhora**. Si la ràdio és lliure, la petició comença a l'acte (per això un `net.status()`
just després de demanar ja diu `connecting`); si no, es refusa amb `E_BUSY`, perquè una app té **un
sol lloc de promesa** i encuar-ne una segona seria deixar una promesa que no es resoldria mai.

**La ràdio no es queda encesa mai per a ningú.** Quan la cua es buida, es desconnecta i s'apaga. Una
tasca que necessita la xarxa —`net.ntp` i `http.get`— la **demana ella mateixa**: primer es
connecta amb el que la placa té desat i després fa la feina, tot dins la mateixa petició. No hi ha cap
estat «estic connectat» que duri: estar en una xarxa és una cosa que una tasca fa durant una estona
(docs/75, docs/90).

| `net.scan([ms])` | **promesa** | Es resol amb **quants** punts d'accés es poden llegir després amb `scan_record`. Sempre és un número: un escaneig que no troba res contesta `0` (mai `true`, que faria petar un `for`) |
| `net.scan_record(i)` | taula o `nil` | `{ssid, rssi}` de la xarxa `i` (1 a N) de l'últim escaneig |
| `net.stored()` | cadena o `nil` | El **nom** de la xarxa que la ràdio té a la seva còpia, que és l'última que va contestar |
| `net.known()` | taula | **Les xarxes que la placa sap** (0.200.56): una taula de `{ssid, pass, last}` en l'ordre de la llista, amb `last` cert a la que va funcionar l'última —el punter de la volta—. **La clau hi és** perquè és el que la comanda `wifi` ja ensenya i una xarxa de la qual no es pot veure la clau no es pot comprovar; la pàgina que l'ensenya la tapa. És la llista de l'app `wifi`, que és qui la fa servir (docs/50) |
| `net.connect_stored([ms])` | **promesa** | **La volta per la llista de xarxes** (0.200.47): comença per l'última que va funcionar, prova cada xarxa desada un sol cop i para a la primera que s'aixeca |
| `net.forget([ssid])` | `true` o `nil, error` | **Esborra una xarxa o totes** (0.200.56): amb un nom, la treu de la llista **i de la còpia del driver** —el camí de `wifi forget <nom>`— i les altres es queden; sense nom, buida la llista sencera. Va per la cua com la resta i **no demana la ràdio**: treure una xarxa desada no és connectar-s'hi. És una decisió de la persona i no un efecte secundari (docs/50) |
| `net.disconnect()` | `true` o `nil, error` | Deixa anar la ràdio |
| `net.status()` | cadena | `"off"`, `"connecting"`, `"up"` o `"failed"` |

- **`net.connect` no bloqueja mai**: comença l'associació i torna de seguida. El nucli mira com va
  a cada torn, i el **termini el compta el sistema**, no la ràdio: si arriba abans que la xarxa, es
  deixa l'intent i la promesa falla amb `E_TIMEOUT` (i la ràdio es desconnecta).
- **Un intent alhora**: si n'hi ha un de corrent, `net.connect` dona una promesa que ja porta
  `E_BUSY`, sense tocar el primer.
- **Els errors arriben com a llançament**, com tota promesa (`await` llança, docs/30 §promeses): es
  recullen amb `pcall`. Codis: `E_UNSUPPORTED` (la placa no té ràdio), `E_BUSY`, `E_NONET` (la xarxa
  ha refusat) i `E_TIMEOUT`.
- **Si l'app mor mentre connecta**, l'intent es deixa anar: ningú no el vol i la ràdio no ha de
  quedar encesa per res (docs/75).

`net.ip()` i `net.rssi()` (1.1.0): **on és la placa** i amb quin senyal. L'adreça la dona el DHCP i no la configuració, o sigui
que una placa que encara no ha pujat contesta `E_NONET` en lloc d'un número inventat. És el que una càmera publica quan l'mDNS no
arriba (docs/47).

### Provisioning: la xarxa la porta el telèfon

La contrasenya **no s'escriu enlloc del repositori**. La placa obre el seu propi punt d'accés i
**l'app d'Espressif** (ESP SoftAP Provisioning, Android i iOS) li passa la xarxa:

1. La comanda `provision` (o una app amb `net.provision('lunokos', 'lunokos-prov')`) obre el
   provisioning **per Bluetooth**, que és el que el fabricant recomana (docs/50).
2. Al telèfon: obrir l'app, triar el dispositiu `PROV_xxxxxx`, escriure el **proof of possession**
   (`lunokos`) i la xarxa i la contrasenya.
3. La promesa es resol **quan la placa és a la xarxa**, no quan rep la contrasenya: si l'associació
   falla, l'app rep `E_NONET` i les credencials queden desades per tornar-ho a provar.

- **On van les credencials** (0.200.47): **la llista de xarxes és del sistema** i viu a la NVS (`lunoknet/list`, amb
  `lunoknet/last` per al punter) i **el que un telèfon provisiona hi entra quan la provisió s'acaba** (0.200.48): el sistema
  pregunta el parell al driver i el desa com una xarxa més. `wifi forget` sense nom buida la llista i la còpia del driver; amb
  un nom, en treu una. La clau es queda **dins d'aquesta llista i a la còpia del driver** i no viatja enlloc més: el que sí que fa
  la comanda `wifi` és ensenyar-la, perquè una xarxa de la qual no es pot veure la clau és una xarxa que no es pot comprovar
  (0.200.49).
- **El POP és el que impedeix que algú altre provisioni la placa** mentre l'AP és obert. L'ATOM no té
  pantalla per ensenyar-ne un de diferent cada cop, així que és una constant de l'app: **canvia-la**
  si et preocupa aquest moment.
- **Un board que ja té xarxa no torna a obrir l'AP**: `net.provision()` hi connecta directament amb
  el que té desat.
- **Després d'un reinici no es connecta sol** (encara): l'app que vol xarxa crida
  `net.connect_stored()`. Encendre la ràdio a l'arrencada és una decisió d'energia i es pren a M6
  amb el número a la mà.
- **`net.scan()` es resol amb un número**, no amb una llista: per saber si la ràdio veu res n'hi ha
  prou, i la llista no cap en un heap de 64 KB. És la primera pregunta quan una app del telèfon
  ensenya una llista buida.
- **`net.add(ssid, pass)` és el camí que no depèn del telèfon**: desa la xarxa a la placa i s'hi
  connecta en una sola promesa. Serveix quan l'app d'Espressif no pot llistar les xarxes (la llista
  la demana **a la placa**, i si l'escaneig falla l'app ensenya una llista buida), i serveix per a una
  placa sense ningú al davant. La comanda `wifi add` ho fa amb el nom i la contrasenya a la
  port sèrie — amb l'avís que **la contrasenya es veu mentre s'escriu**, que és el preu de no tenir
  pantalla.

## `http`

Una pàgina, i prou: una crida, una promesa, i la resposta és el codi d'estat i el cos.

| Crida | Torna | Notes |
|---|---|---|
| `http.get(url[, max_bytes[, ms]])` | **promesa** | Es resol amb `{status, body, bytes}`; **16 384 B** de cos i **20 000 ms** de termini per defecte. **I el segon lloc també pot ser una taula** (1.1.7): `{max_bytes =, ms =, cert =, insecure =}` |
| `http.download(url, path[, ms])` | **promesa** | Es resol amb `{status, path, bytes}`; **la pàgina sencera va al fitxer** i no passa pel heap, per llarga que sigui. El tercer lloc també pot ser una taula `{ms =, cert =}` (1.1.7) |
| `http.post(url[, ms])` | **promesa** | **Una ordre** (0.199.3): `POST` amb el cos buit, i es resol amb `{status, body, bytes}` com una pàgina. És el que un servidor de mitjans demana per a `PlayPause`, `Seek` o `ToggleMute` |

- **Va per la cua com la resta.** No cal `net.connect` abans: la petició es porta la xarxa ella
  mateixa (amb el que la placa té desat) i la deixa anar en acabar (docs/75).
- **`http.post` és per a les ordres i prou** (0.199.3, i va néixer del `405` de Jellyfin: *«This system cannot POST: the
  command did not go»*): canvia el verb i **el cos és buit** —una ordre amb cos no l'ha demanada ningú i no hi és—, i la resta
  del camí és el d'una pàgina: la cua, la xarxa que s'encén i es deixa anar, el termini i el codi. Una ordre que contesta
  `204` és una ordre que ha anat bé.
- **`status` és el codi HTTP i no és un error**: un `404` és una resposta i arriba amb el seu cos.
  Els errors són els de la llista de baix.
- **El cos és una cadena de bytes** (`body`, i `bytes` en diu la llargada): pot no ser text i pot
  tenir zeros a dins.
- **`max_bytes` és un sostre i no un consell**: si la pàgina és més llarga, la promesa falla amb
  `E_TOOBIG` i **no arriba res tallat**. Mitja pàgina llegida com una pàgina sencera és pitjor que
  un error.
- **L'adreça té un màxim de 192 B** (el que porta la cua): una de més llarga es refusa amb
  `E_TOOBIG` en comptes de tallar-se, perquè mitja adreça demana una altra pàgina.
- **Una pàgina que no cap enlloc no es perd: va a un fitxer.** `http.download` la deixa sencera al
  camí que se li dona —`{status, path, bytes}`, i el fitxer és de qui llegeix el disc, amb
  `fs.open`—, i al prompt `http <url>` fa el mateix tot sol quan la pàgina passa dels 16 384 B: la
  desa a la targeta (o a la flash si no n'hi ha) i en diu el camí. **Mitja pàgina no arriba mai**: un
  fitxer que no és la pàgina sencera s'esborra i la promesa falla (docs/70).
- **El lloc on va la pàgina és el d'un fitxer**, i no un de qualsevol: una app escriu on escriuria
  amb `fs.write` —el seu `/data/<id>/`—, i el prompt, a qualsevol disc muntat escrivible (docs/70).
  Un camí que no és d'un disc d'aquesta placa refusa la petició amb `E_UNAVAIL` abans de demanar res
  al servidor.
- **Cada pàgina diu qui la demana** (1.0.10): el client de la placa porta un `User-Agent` de tot el sistema —`lunokOS (ESP32;
  +https://github.com/lunokjod/lunokOS)`— i no un de cada app, i l'emulador fa servir el mateix nom amb el seu `curl`. És el que
  demana un servei que dona les seves dades sense clau —els trossos de l'OpenStreetMap són el cas que el va fer posar— i el que
  fa que les peticions d'aquesta placa no es confonguin amb les de qualsevol (docs/40, docs/50, docs/85).
- **El TLS no es pot desactivar i cap certificat viu al repositori**: la placa fa servir el paquet
  d'autoritats que porta el build d'Arduino, i un servidor que no hi és sota rebota amb `E_TLS`
  (docs/50).
- **I un servidor amb certificat propi es pot fixar** (1.1.7): `cert` és el **PEM** del certificat que s'espera, i amb ell la
  sessió es verifica **contra aquest i contra cap altre** —el paquet d'autoritats no hi entra i el nom del servidor ja no és el que
  decideix res—. Un `cert` que no és el del servidor fa fallar la connexió amb `E_TLS`, i el PEM es dona sencer (mil bytes com a
  molt; el que no hi cap es refusa amb `E_TOOBIG`).
- **I `insecure` és l'altra cara, la que no pot validar res** (1.2.5, i va néixer de la càmera d'aquest sistema): el certificat
  d'un aparell autosignat el fabrica l'aparell mateix i cap autoritat l'avala, o sigui que **no hi ha res a validar**. Amb
  `insecure = true` la connexió es fa **xifrada amb el certificat que el servidor doni**: la clau, el cos i la resposta no viatgen
  en clar, i el que no es pot afirmar és que el servidor sigui qui diu ser. No és una drecera per a servidors de debò —per a
  aquests hi ha el paquet del build— sinó el que queda quan l'única cosa possible és xifrar. Si hi ha `cert` i `insecure` alhora,
  mana `cert`.

```lua
-- La foto d'una càmera d'aquesta casa: el seu certificat es fixa i la clau va a la URL (docs/47).
-- La càmera d'aquest sistema: el seu certificat és autosignat i el que es demana és xifrat, no identitat (docs/47).
local r = http.download('https://lunokOS-5346.local:443/take_picture/?key=' .. key, fs.data('foto.jpg'),
                        { ms = 30000, insecure = true }):await()
```
- **Codis**: `E_NONET` (la placa no té cap xarxa desada on connectar-s'hi), `E_TIMEOUT`, `E_TOOBIG`,
  `E_TLS`, `E_HTTP`, `E_NOSPC`, `E_IO` (el disc no ha pogut escriure la pàgina), `E_UNAVAIL` (el
  lloc on havia d'anar no hi és) i `E_BUSY`.
- **`E_BUSY` és un «més tard» i no un «no»**, i el seu `message` diu quin dels dos és (0.200.60): la
  taula d'error d'una pàgina porta sempre `code` i `message`, i `the network is doing something else`
  vol dir que **la pàgina no s'ha ni demanat** —la ràdio era fent una volta de connexió, una
  exploració o una altra pàgina en aquell moment—, mentres que `the page did not come` vol dir que sí
  que es va demanar i que el que va refusar va ser el driver (i llavors `code` és la frase del driver
  quan en té una, com fa la resta de la xarxa). Una app que baixa alguna cosa **ha de tornar-hi**, i
  no donar la feina per perduda al primer torn: la finestra de tres segons, una exploració de vint o
  una altra pàgina fan que el primer torn caigui molt sovint. El que no s'ha de fer és esperar-se'n
  una promesa: una pàgina refusada així no ha començat mai (docs/30, docs/75).
- **I `E_IO` diu per què** (0.200.62): el disc també té paraules seves. Quan el volum refusa la pàgina —no
  hi cap, no obre el fitxer, es queda a mig escriure— el `message` no és el genèric `the page did not
  come` sinó el que el driver ha vist, amb les xifres: `the page is 12 000 B and the volume has 3 000 B
  free`, `the volume did not open /data/weather/forecast.json`, `the volume stopped after 4 096 B`. Una
  targeta plena i un camí que no s'obre no s'assemblen, i la persona ha de poder-les distingir sense un
  flaix més (docs/30, docs/70, docs/75).
- **La ràdio no queda encesa**, i la pàgina no es queda enlloc: el cos viu dins la cadena de Lua i,
  quan l'app el deixa anar, el recull el recolector; el d'un `http.download` viu al disc i és de qui
  l'obri.

```lua
local ok, page = pcall(function() return http.get('https://example.com/'):await() end)
if not ok then
  console.print('no page: ' .. tostring(page and page.code))
  return
end
console.print(page.status .. ' (' .. page.bytes .. ' bytes)')
console.print(page.body)
```

Una pàgina que no cap al heap es baixa a un fitxer i es llegeix per trossos:

```lua
local r = http.download('https://example.com/gran.html', '/data/jo/gran.html'):await()
console.print(r.status .. ' (' .. r.bytes .. ' bytes a ' .. r.path .. ')')
local f = fs.open(r.path, 'r')
console.print(f:read(200))
f:close()
```

El que es veu en una app és el que torna la promesa: `{status, body, bytes}`, amb el cos sencer a la
memòria quan hi cap.

## `fs`

| Crida | Torna | Notes |
|---|---|---|
| `fs.mounts()` | taula | `{path, type, writable}` de cada muntatge, sense l'espai (vegeu `fs.space`). L'ordre és el de la taula del nucli i n'hi caben **deu** |
| `fs.space([path])` | taula o `nil, error` | `{total, free}` del muntatge on viu el camí; `E_UNSUPPORTED` si el backend no ho sap |
| `fs.list(path)` | taula | `{name, type, size, mtime}` de cada entrada |
| `fs.stat(path)` | taula o `nil, error` | `{type, size, mtime}` |
| `fs.measure(path)` | `{files, folders, bytes}` o `nil, error` | **Què hi ha dins d'una carpeta, sense tocar-la** (1.0.12): el mateix passeig de `rm -r` sense l'esborrat, que és el del nucli (`vfs::measure`) i no una segona recursió. És el que una pàgina pregunta abans de dir què s'emporta un esborrat: la targeta de Files ho diu amb aquests tres nombres. Una carpeta que no hi és són zeros i no un error, i el passeig s'atura als sis pisos on s'atura tot arbre d'aquest sistema (docs/70) |
| `fs.remove_all(path)` | `{files, folders, bytes}` o `nil, error` | **Una carpeta i tot el que té a dins, enlaire** (1.0.12): la recursió que el prompt (`rm -r`) i el desinstal·lador ja tenien al nucli (`vfs::drop_tree`), dita a una app, i contesta el que ha anat per poder-ho dir en una línia. **Un fitxer no és aquesta porta**: `fs.remove` el pren, i demanar-la per un fitxer dona `E_INVAL` en lloc d'un esborrat que no ha passat (docs/70) |
| `fs.mkdir(path)` / `fs.remove(path)` / `fs.rename(a, b)` | — | El model de permisos dels fitxers no existeix encara i avui escriure el decideix el terreny de l'app, no el manifest: l'únic permís que hi ha és `admin` a la llista del manifest, que és una taula de crides i no un dret sobre el disc (0.189.99, docs/40) |
| `fs.format(path)` | `{erased}` o `nil, error` | **Buida el volum on viu el camí** (0.171.0, i la flash des de la 0.171.1): cada fitxer i cada carpeta de la seva arrel, i `erased` diu quants n'han anat. A `/nvs` esborra **totes les claus** del magatzem; a `/sd` deixa la targeta buida i **amb el seu FAT**, i a `/littlefs` buida la flash del sistema i li deixa el seu superblock, perquè el que s'esborra és el contingut i no el sistema de fitxers. El camí ha de ser un volum i no una carpeta (docs/70) |
| `fs.pack(path, to[, side[, gamma]])` | enters o `nil, error` | **Una foto convertida al format del vidre, on l'app digui** (1.0.10): el sistema descodifica el fitxer, l'encaixa en un quadre de `side` píxels de costat (`256` si no es diu, i mai més de 256) i l'escriu **a `to`** com el mateix `ICS1` de quatre bits que el vidre pren i que `ui.image`/`canvas:image` pinten sense descodificar res. Torna els bytes escrits. **No és `fs.thumbnail`**: un cau viu al costat de la seva foto i mai és la foto mateixa, i això va exactament on se li diu **encara que la foto ja tingui la mida del quadre** —el que es demana és l'empaquetament i no un dibuix més petit—. És el que fa que un tros del mapa sigui una còpia de la targeta i no una descompressió a cada pintada. **I `gamma` és el to** (1.0.12): la corba amb què el gris d'un píxel es torna un nivell del vidre, `1.0` si no es diu —el gris tal com és, que és el que vol la cara d'un llibre— i més gran enfosqueix els tons mitjans i deixa el paper i la tinta on eren. El mapa la fa servir amb `3.0` perquè el paper d'OpenStreetMap és 242 de 255 i un edifici 213, o sigui **catorze i tretze de setze**, i sense la corba el dibuix és un rentat (docs/40, docs/46, docs/70) |
| `fs.open(path[, mode])` | objecte fitxer | `mode`: `"r"`, `"w"`, `"a"`, `"r+"` |
| `fs.read(path[, max])` | cadena o `nil, error` | El fitxer sencer, o com a molt `max` bytes |
| `fs.read_at(path, offset, len)` | cadena o `nil, error` | Accés aleatori sense obrir |
| `fs.write(path, data)` | enters | Escriu sencers (temporal + reanomenar) |
| `fs.data([sub])` | cadena | `/data/<id>` (sense barra final, que és el que diu el codi) o `/data/<id>/<sub>` amb un nom a dins |
| `fs.cfg([unitat])` | taula o `nil, error` | `{unit, dir}`: on van els ajustos d'aquesta app. Amb `"auto"`, `"sd"` o `"littlefs"` els mou (docs/70) |
| `fs.thumbnail(path[, max])` | camí o `nil, error` | **La cara d'un fitxer, feta pel sistema** (0.192.38, l'amo: *«no han de ser les apps qui facin els thumbnails, sinó el sistema. Que revisi si hi ha thumbnail i si no hi ha, el genera»*): el camí del cau que hi ha **al costat** de la foto —`.<nom>.cache.ics`, un `ICS1` de quatre bits per píxel— i, si no hi és, el sistema l'escriu abans de contestar; o **el camí de la foto mateixa** quan ja és tan petita com una cara. `max` és el costat més llarg del cau, `64` si no es diu i `256` com a sostre. **L'app no escala, no codifica i no escriu res**: diu quin fitxer dibuixa i rep una foto que `ui.image` sap pintar, i així la icona d'un fitxer pot ser el fitxer. Un cau que hi és i és sencer **no s'escriu**, l'espai es pregunta **abans** d'escalar i una escriptura que falla **esborra** el que ha deixat; el cap del fitxer es llegeix abans que el fitxer sencer, o sigui que un text o un llibre es refusen amb mig kilobyte. El que s'escriu és **del sistema** i no de l'app, com el cau d'un llibre (docs/46, C11, docs/70) |

**Avui hi ha** `fs.open`, `fs.list`, `fs.stat`, `fs.read`, `fs.read_at`, `fs.write`, `fs.mkdir`,
`fs.remove`, `fs.measure`, `fs.remove_all`, `fs.rename`, `fs.format`, `fs.data`, `fs.mounts`, `fs.space`,
`fs.thumbnail`, `fs.pack` i `fs.cfg`.

De l'**objecte fitxer** (`f = fs.open(path[, "r"|"w"|"a"|"r+"])`):

- `f:read(n)` i `f:read("*l")` tornen **`nil`** al final del fitxer (com a Lua); `f:read("*a")` torna la resta i, si no en queda, la cadena buida.
- `f:write(s)` torna els bytes escrits, i **no és atòmica**: per deixar un fitxer sencer o res, `fs.write`.
- `f:seek(["set"|"cur"|"end"[, off]])` torna la posició nova; `f:size()`; `f:close()`.
- `f:flush()` no fa res: cada escriptura ja va al backend, i el fitxer és sencer quan es tanca.
- **Hi ha vuit fitxers oberts com a màxim**, i el novè dona `E_NO_HANDLES`. Les lectures i escriptures
  senceres (`fs.read`, `fs.write`) també obren i tanquen pel mateix camí, així que amb vuit fitxers
  oberts no hi cap res més fins que se'n tanqui un.

El que una app ha de saber:

- **Cap fitxer és massa gran per llegir-lo**: el sistema el llegeix en **finestres de 512 B** que van
  omplint la cadena de Lua, així que ni el fitxer sencer cap en un buffer de C ni l'app ha de saber
  res de finestres. L'únic límit és la **memòria de l'intèrpret**; per això un fitxer gran es llegeix a
  trossos amb `fs.open` i `file:read(n)`.
- `fs.read(path[, max])`: amb `max`, **com a molt** aquests bytes (un prefix d'un fitxer més gran);
  sense `max`, el fitxer sencer. `file:read(n)` torna fins a `n` bytes, `file:read("*a")` fins al final
  i `file:read("*l")` una línia **sencera**, sigui com sigui de llarga.
- `fs.write` és **atòmica**: escriu un temporal al costat i el reanomena. Si falla a mitges, el
  fitxer vell segueix sencer. Torna els bytes escrits.
- **Una app només escriu dins el seu terreny**, `/data/<id>/` (`fs.data([sub])` en dona el camí),
  `/cfg/` (que és el seu `cfg/<id>/`) i **`/rtc`**, i no pot llegir el d'una altra: això dona
  `E_INVAL`, no `E_NOENT`. Fora del seu terreny només pot **llegir** `/res/` —el seu, que és
  `apps/<id>/res/` al costat de l'app—, `/apps/` i `/sd/`; les unitats del sistema (`/littlefs/`,
  `/nvs/`) no són seves i també responen `E_INVAL` (docs/70).
- **`fs.format` és l'única porta que arriba fora del terreny de l'app** (0.171.0). No és un forat del
  model: és el que vol dir buidar un volum, i el que la tanca és la targeta d'avís que ha de respondre
  una persona —la pàgina de `wipe` no fa res sense un accept— (docs/70, docs/90). **El camí ha de ser un
  volum** i no una carpeta: `/nvs`, `/sd` i `/littlefs` ho són i `/sd/notes` respon `E_INVAL`.
  **I una carpeta d'un volum tampoc no ho és** (0.171.1): `/data`, `/apps`, `/res` i `/fonts` són files de
  la mateixa flash, o sigui que buidar-ne una buidaria el disc sencer sota el nom d'una carpeta, i el
  nucli ho refusa amb `E_INVAL` (docs/70).
- **`/littlefs` és un volum com la targeta** (0.171.1): es buida fitxer a fitxer i carpeta a carpeta i
  **conserva el seu superblock**, perquè el que s'esborra és el contingut i no el sistema de fitxers.
  És la porta que deixa la placa amb el prompt i res més —les apps del sistema, les seves imatges i les
  cares viuen allà— i per això la targeta d'avís de `wipe` la descriu així (docs/70).
- **`/rtc` i `/fram` són l'excepció i són memòria crua**: 7 168 B que sobreviuen a un son profund i
  256 B que no necessiten el corrent, sense mapa ni claus, i **el format el decideix l'app que hi
  escriu** (`/rtc` a seques, que és el fitxer sencer). S'hi escriu amb un mànec —`fs.open('/rtc',
  'w')` i `file:write(…)`— o amb `fs.write` des de la 0.65.1, que hi va **al lloc** perquè una
  escriptura atòmica necessitaria un reanomenament que una memòria no té: els bytes al començament i la
  resta de la memòria a zero, i `E_NOSPC` si no hi cap sencera. `fs.space` diu la mida de cadascuna i
  tota lliure, perquè no s'hi assigna res (docs/50, docs/70).
- **No hi ha quota**: el que doni el disc. Quan s'ha acabat, l'escriptura respon `E_NOSPC` i el fitxer
  vell queda sencer, perquè `fs.write` és atòmica.
- `fs.stat` torna `{type = "file"|"dir", size, mtime}`; `mtime` és **l'hora de modificació en segons de l'època** tal com
  la guarda el disc —la de littlefs, que la desa (`LITTLEFS_USE_MTIME`), i la de la targeta—, i **0 quan aquell backend no
  en té** (una memòria no té rellotge, i un `/nvs` guarda entrades i no fitxers). Un zero no vol dir «molt vell»: vol dir
  «ningú no ho sap», i una app que decideix amb l'edat d'un fitxer baixa quan el llegeix així (0.199.0, docs/70).
- `fs.list` torna una taula de `{name, type, size, mtime}` en l'ordre que dona el directori.
- **`/cfg/` és el lloc dels ajustos de l'app i no cal saber on és**: `fs.write('/cfg/s.json', s)`
  acaba a `cfg/<id>/s.json` de la unitat que el sistema hagi triat —la targeta si n'hi ha, la flash
  si no—, i `fs.cfg()` ho diu (`{unit = "sd"|"littlefs", dir = "/sd/cfg/<id>"}`) quan a l'app li
  interessa ensenyar-ho. `fs.cfg("sd")` ho mou; una unitat que no hi és respon `nil, E_UNAVAIL`, i
  els fitxers que ja hi havia **no es mouen** (docs/70).
- **Per veure-ho de mà**: `mounts` al prompt llista els muntatges i l'espai de cadascun.
- **`fs.mounts()` no pregunta l'espai**: la llista surt del que el nucli té muntat, i prou. Preguntar
  l'espai vol dir passejar pel sistema de fitxers, i una app que només vol la llista no ho ha de
  pagar.
- **`fs.space(path)` és la que ho pregunta**, i diu la veritat: `nil, {code = "E_UNSUPPORTED"}` quan
  el backend no ho sap. A l'emulador dona **els números de la placa** —la partició de la flash, la
  targeta de 16 GB i, al `/rtc`, la seva mida, tota lliure—, i a la placa els de debò; el `/nvs` no
  els dona a cap de les dues bandes, perquè guarda entrades i no bytes (docs/70, docs/85).
- **Els camins amb espais van entre cometes** a la shell, no a Lua: `cat "res/el meu fitxer.txt"`.
  Des de Lua el camí és una cadena i els espais són espais.

Objecte fitxer: `f:read(n)`, `f:read("*l")`, `f:read("*a")`, `f:write(s)`,
`f:seek([whence[, off]])`, `f:flush()`, `f:size()`, `f:close()`. Si no es tanca, el recol·lector el
tanca, però el comptador de fitxers oberts és de 8: tancar és cosa de l'app.

## `store` ⏳

**Avui no hi és.** És el contracte d'una cosa que encara no s'ha demanat: clau-valor petit per app,
sobre `/data/<id>/store.json`, amb claus de 15 caràcters com a màxim.

| Crida | Torna |
|---|---|
| `store.get(k)` | valor o `nil` |
| `store.set(k, v)` | — |
| `store.remove(k)` | — |
| `store.all()` | taula |
| `store.clear()` | — |


## `serial`: el port sèrie cedit (0.189.20)

El port sèrie d'una placa és **dues coses alhora**: la manera d'entrar-hi quan no hi ha vidre —el prompt, el registre, l'eco— i
un fil que una app pot necessitar **sencer**. Aquest mòdul és l'interruptor, i és **un sol propietari**:

| Crida | Torna | Notes |
|---|---|---|
| `serial.claim()` | `true` o `nil, error` | **El port passa a ser de l'app.** Mentres ho és, **el sistema no hi escriu res** —ni prompt, ni eco del registre, ni la taula de `stats`— i les paraules de l'app (el seu `console.print`, el seu `sys.read_line`, els codis de `term`) **hi segueixen anant**, perquè és ella qui el té. `E_BUSY` si ja és d'algú altre: dos amos d'un fil és el desori que aquesta porta existeix per evitar |
| `serial.release()` | `true` o `nil, error` | I torna al sistema. `E_UNAVAIL` si no era cedit; només el qui el té el pot donar |
| `serial.claimed()` | booleà | Si el port és d'algú, que és el que una pàgina pregunta abans de dir «el port és meu» al vidre |

- **Qui llegeix**: el sistema llegeix el port **una vegada per torn** (`kernel::poll`) i `shell::feed` entrega el que arriba a
  l'app que és al davant i **no es queda res** (0.160.0). O sigui que «el sistema no llegeix» ja és el que passa quan una app
  hi és; el que afegeix la cessió és **el silenci de tornada**.
- **Qui dona el port**: `serial.release()`, i **el nucli quan l'app s'acaba** —la mateixa regla que el llum del M5Atom: un port
  cedit a una app que ja no hi és és un port que una persona no pot recuperar—. El de la persona no es toca.
- **I des del prompt** hi ha la comanda `serial` (sense res diu de qui és), `serial claim`, `serial release` i **`serial send
  <path>`** (0.192.61, l'amo: *«Crea una subcomanda a serial anomenada "send" "serial [send] [/path/filename]" que permeti enviar
  un arxiu per port serie, usant el bloqueig de serial per evitar soroll.»*). Una persona que cedeix el port es queda **un
  teclat que no fa eco** per poder escriure `serial release` a cegues: és l'única manera de tornar sense desendollar la placa
  (docs/50).
- **`serial send` és un fitxer i prou pel cable**: agafa el bloqueig ell mateix (si el té la persona l'aprofita i no el torna,
  perquè no era seu), escriu el fitxer **byte a byte i sense el filtre dels codis** —un `0x1b` a dins hi arriba, que un `cat`
  no faria— i el deixa anar en acabar, amb un `flush` abans perquè la cua de la UART no es barregi amb el que vingui després.
  Si el port és d'una app **no hi envia res** i diu de qui és: dues coses al mateix cable és el que el bloqueig existeix per
  evitar. **Control+C l'atura** (la mateixa tecla que atura `log follow`), i com que mentres el port és cedit no hi ha consola,
  el que ha passat s'escriu **després** de tornar-lo —i si era de la persona, només al registre, que es llegeix amb `serial
  release` i un `log` al darrere—. La línia és `[I][SERIAL] sent 33 B of /sd/x.bin to the wire in 4 ms` (docs/30, docs/50, docs/70).

## `crypto`: l'aritmètica que un secret necessita (0.190.258)

**Quatre crides i prou**, perquè un fitxer de contrasenyes necessita exactament quatre coses —entropia, una clau, un segell i
una obertura— i tota la resta (el format del fitxer, les pantalles, què s'escriu al voltant del bloc) és de l'app. És el
`paperos.crypto` del projecte del paper amb els mateixos quatre noms **i el mateix bloc**, o sigui que un vault escrit allà
s'obre aquí i a l'inrevés (`docs/45`).

```lua
local salt = crypto.random(16)                  -- 16 bytes del generador de la placa
local key  = crypto.key(password, salt, 10000)  -- 64 bytes, i és el que costa
local blob = crypto.seal(key, text)             -- nonce(12) | xifrat | etiqueta(16)
local back = crypto.open(key, blob)             -- el text, o nil i el motiu
```

| Crida | Torna | Notes |
|---|---|---|
| `crypto.random(n)` | cadena de `n` bytes | `n` és **d'1 a 64**: un salt i un nonce són per a què serveix, i qui en vulgui més en demana més vegades. `E_UNAVAIL` si la banda no té cap font d'atzar, i llavors **no es torna un salt que tothom sap** |
| `crypto.key(password, salt, iterations)` | 64 bytes o `nil, error` | **Aquesta és la lenta, i ho és a posta**: PBKDF2-HMAC-SHA256. La contrasenya no pot ser buida (128 B com a molt), el salt de 8 a 64 B, les iteracions **de 1 000 a 100 000**, i cada derivació deixa la seva línia —`[CRYPTO] key: 10000 iterations, 16 bytes of salt, 93 ms`— i la seva fila de comptadors (`crypto.key` a `stats`), perquè el preu es tria amb un número mesurat i no amb un comentari |
| `crypto.seal(key, text)` | `nonce \| xifrat \| etiqueta` o `nil, error` | ChaCha20 amb el comptador a zero i l'etiqueta són els **primers setze bytes d'un HMAC-SHA256** del nonce i el xifrat —xifrar i després autenticar, o sigui que un byte canviat es **refusa** i no es desxifra en escombraries—. El nonce és **nou a cada crida**: segellar el mateix text dues vegades no dona els mateixos bytes, i un xifratge de flux que repeteix un nonce amb una clau repeteix el seu flux |
| `crypto.open(key, blob)` | el text o `nil, error` | Una clau equivocada i un fitxer canviat són **la mateixa resposta a posta**: dir-los l'un de l'altre diria a qui té el fitxer si la contrasenya era a prop |

- **La clau és de 64 bytes i és UNA cadena**: els primers 32 són del ChaCha20 i els últims 32 de l'HMAC. Una clau amb dues
  feines és la manera clàssica de convertir dues primitives bones en una de dolenta, i un script que l'hagués de partir seria
  un script que la pot partir malament.
- **Comparar una etiqueta no és `memcmp`**: `equal_bytes()` llegeix tota l'etiqueta, o sigui que el temps que triga no diu
  res sobre quin byte era el dolent.
- **El text d'un bloc és de 16 KB com a molt** —una entrada de bloc és un vault sencer i una escriptura del disc— i el que no
  hi cap es diu amb el seu motiu.
- **L'aritmètica és del nucli i ve del projecte del paper sencera** (`lib/kernel/src/crypto.cpp`): SHA-256, HMAC-SHA256,
  PBKDF2-HMAC-SHA256 i ChaCha20, **sense mbedTLS**. No és un descuit: la suite d'aquest sistema és la d'un PC que no té
  ESP-IDF a dins, i el bloc que aquestes quatre fan és el que el projecte del paper desa (`docs/45`). Cada primitiva té la
  seva norma a `test/test_crypto`, amb la secció nomenada al costat dels números.
- **I l'atzar**: `pal::random_bytes()` és la porta que **demana entropia a la banda cada cop** —a la placa el generador del
  xip, amb la finestra documentada quan la ràdio no hi és; al PC el remenador que la tirada va sembrar—, i no el `random()`
  de sempre, que és prou per a sembrar una simulació i no per a un salt.

## `led`

El llum de la placa: **un** LED al ATOM Lite i **vint-i-cinc** al Matrix (5 per 5, un panell). El
contracte és el mateix als dos —`led.set` pinta **tot el llum** d'un color i `led.pixel` en pinta
**un**— i el que canvia és quants n'hi ha, que ho diu `led.caps().count` (docs/50).

**I una llum pot ser la de fons del vidre** (0.190.99): la T5 E-Paper S3 Pro té **una** llum darrere el panell, blanca, i el
contracte és el mateix perquè l'app no ha de saber què hi ha a l'altra banda del pin. El que canvia és que **un color hi és una
intensitat**: la placa en treu la lluminància (0,299 del vermell, 0,587 del verd i 0,114 del blau), o sigui que `led.set(255, 255,
255)` és la llum al màxim, `led.set(0, 0, 0)` l'apaga i un color qualsevol dona la claror que l'ull li donaria. `led.caps().count`
diu **1** i el màxim és 255, com a qualsevol altra placa. Neix apagada —la llum és corrent que ningú no ha demanat— i **els efectes del sistema no la toquen** (0.190.112): el respir de l'arrencada,
l'SOS d'un error, la ràdio i l'alarma són coses que la placa **diu**, i una retroil·luminació no diu res. El que hi ha és el nivell triat a
*Use backlight*, i el color que demani una app mentre és al davant (docs/50). **I el
número que demanes és el deure, recta i de vuit bits** (0.190.102, l'amo: *«lo del led ha estat una mala idea, deixa'l com abans»*):
entre la 0.190.100 i la 0.190.101 hi va haver una corba de la percepció amb dotze bits i rampa de maquinari, i la placa va dir que no —
feia els mateixos salts i la llum s'apagava abans—. El que hi ha és el de sempre (docs/50).

**Dues capes i prou.** El **sistema** diu què fa la placa —arrenca, la ràdio treballa, salta una
alarma, alguna cosa ha fallat—, i **l'app** hi pot posar el que vulgui mentre viu: el que demana
l'app guanya mentre dura, i quan se'n va el llum torna a ser del sistema (docs/50).

| Crida | Torna | Notes |
|---|---|---|
| `led.caps()` | `{count, max, taken, role, backlight}` | Quants llums té la placa, **fins a quin valor** es pot encendre un canal, si algú els ha pres (una app amb un color o amb un efecte) i **què és aquesta llum** (0.190.106): `role` és `light` —una llum que diu coses: el respir, l'SOS, el color que demana una app— o `backlight` —la llum que **il·lumina el vidre** i que es governa amb `cfg.backlight`—, i `backlight` és el booleà de la mateixa pregunta. Una pàgina que vulgui ensenyar el commutador del vidre pregunta això i no el nom de la placa (docs/50) |
| `led.set(r, g, b)` | `true` o `nil, error` | El color que vol l'app **mentre és al davant**, a tots els llums. **`E_BUSY`** si el llum està ocupat (vegeu «La interrupció») o si l'app té un efecte corrent |
| `led.pixel(i, r, g, b)` | `true` o `nil, error` | **Un** llum: `i` compta des de zero, i un índex que la placa no té es refusa amb `E_INVAL`; `E_BUSY` si el llum està ocupat |
| `led.off()` | `true` o `nil, error` | El mateix que `led.set(0, 0, 0)`, i es llegeix millor |
| `led.play(t)` | `true` o `nil, error` | Un **efecte** que corre sol mentre l'app fa la seva feina (vegeu més avall) |
| `led.stop([ms])` | `true` o `nil, error` | Deixa anar el llum: **ara** (sense número) o amb un **fade a negre** de `ms` mil·lisegons |
| `led.effect()` | taula o `nil` | L'efecte que l'app està jugant, amb `kind`, `color`, `period`, `cycles`, `pixel`, `level` i **`elapsed`** (quants ms fa que corre). `nil` si no n'hi ha cap |
| `led.system([nom[, t\|"default"]])` | taula o `true` o `nil, error` | Els quatre efectes del sistema: sense arguments els quatre, amb un nom aquell, amb una taula el canvia, amb `"default"` hi torna a posar el del fabricant |

### `led.play`

```lua
led.play{kind = 'breathe', color = {0, 0, 200}, period = 3000, cycles = 2, level = 120}
led.play{kind = 'sos', color = {200, 0, 0}}                       -- un avís de socors
led.play{kind = 'blink', period = 500, cycles = 0}                -- fins que es pari
led.play{kind = 'breathe', pixel = 12, period = 2000, cycles = 0} -- un llum del panell
```

| Camp | Per defecte | Què és |
|---|---|---|
| `kind` | **obligatori** | `breathe` (la intensitat puja i baixa com una respiració), `blink` (encesa i apagada), `sos` (el codi Morse del socors), `bounce` (una pilota que bota cada cop més de pressa), `steady` (**quiet**, al nivell que demana i sense moviment, que és el cinqué des de la 1.0.2) o `none`/`off` (cap) |
| `color` | blanc | `{r, g, b}`, cada canal de 0 a 255 i retallat pel sostre de la placa |
| `color2` | el mateix que `color` | L'altre extrem de la **rampa**: l'efecte va del primer color al segon al llarg de cada cicle, que és el que fa que un respiració derivi i un rebot canviï de to a mesura que es fa més ràpid |
| `period` | **15 000** breathe, **800** blink, **200** sos, **700** bounce | Un **cicle sencer** en mil·lisegons; al `sos` és **un punt** i prou, i una volta del missatge són 34 punts amb els seus silencis. **Al `steady` no s'usa**: una llum que hi és no té velocitat |
| `cycles` | `0` | Quants cicles abans de deixar anar el llum. **`0` vol dir per sempre**: fins que es pari o fins que l'app marxi |
| `pixel` | `-1` | `-1` és **tot el llum**; un número és **un** llum del panell, comptat des de zero, i la resta queden apagats. Un número que la placa no té es refusa amb `E_INVAL` |
| `level` | **20** | El més brillant que pot arribar aquest efecte, sobre 255. Vint de sèrie perquè un llum que diu una cosa no ha de ser el més brillant de la taula; una app que en vulgui més ho demana, i el sostre de la placa encara mana per sobre |

- **Un efecte no atura l'app ni el nucli.** No hi ha cap fil nou ni cap espera: el nucli pregunta
  a final de cada torn quin color toca **en aquell mil·lisegon**, i el pinta si ha canviat. Si un
  torn arriba tard, es pinta el frame d'aquell moment i no una cua de frames pendents, o sigui que
  el llum no pot anar ni endarrerit ni estirat (docs/10, docs/75). El preu és el d'un app que no
  cedeix: la llum es queda quieta igual que tot el sistema (docs/20).
- **Un període per sota de 120 ms s'arrodoneix a 120.** Un llum que parpelleja cada mil·lisegon no
  és un missatge, és una molèstia, i el terra és del nucli i no de l'app (docs/50).
- **`led.set` atura l'efecte**: l'última cosa que demana l'app és el que fa el llum. I prendre'l
  també acaba un moment del sistema que estava passant, perquè un moment és una nota i no un estat
  (vegeu més avall).
- **`led.stop(ms)` fa el fade des del que s'està veient** i després dona el llum al sistema, que aquí
  vol dir apagar-lo si no hi ha res més a dir.

### La interrupció: qui mana quan

El **sistema interromp l'app** quan ha de dir una cosa seva (una alarma, un error). I allò que l'app
havia posat **no es perd**:

1. **Abans de dir res**, el sistema desa el que l'app tenia —el color, el frame pintat llum a llum o
   l'efecte, amb el punt del cicle on era— i neteja la capa de l'app.
2. **Durant el moment, el llum és del sistema**, i l'app no el pot tocar: `led.set`, `led.pixel`,
   `led.off` i `led.play` responen **`E_BUSY`**. Per tocar el llum a mà, res no l'ha d'estar animant.
3. **Quan el moment s'acaba**, el llum de l'app **torna exactament com era** (l'efecte continua on
   era, no al final de la interrupció) i el nucli crida **`on_light()`** de l'app, perquè durant el
   moment l'app pot haver canviat d'idea i el llum no l'ha escoltat (docs/40).

```lua
function on_light()
  -- El sistema ha acabat de dir la seva i el llum torna a ser meu.
  led.set(0, 0, 40)
end
```

**Qui guanya, en ordre**: un error tapa una alarma, una alarma tapa la ràdio i qualsevol cosa tapa
la respiració d'arrencada. La **ràdio** i la respiració d'arrencada **no són interrupcions**: són el
fons, i un color o un efecte de l'app els substitueix sense esperar ni haver de tornar-hi.
Un **error** que salta mentre hi ha un moment més fluix el substitueix (i no el desa: el moment no és
de l'app).

**I una persona mana sobre tots dos**: `led 00ff00` a la consola para el moment, no desa res i posa el
color que demana la persona (docs/30).

### Els quatre moments del sistema

| Moment | Què fa de sèrie | Quan |
|---|---|---|
| `boot` | respiració **blanca** que deriva a blau pàl·lid, 4 cicles de 15 s, nivell **20** | quan la placa arrenca, i **s'acaba**: un llum que respira tota l'estona en una taula és energia gastada per ningú. Un color o un efecte de l'app el substitueix sense avisar i sense que torni |
| `radio` | respiració **blava** que deriva a cian, 9 600 ms, nivell **48** | mentre la ràdio treballa (Wi-Fi, Bluetooth o ESP-NOW), i **només quan el Bluetooth no té ningú a l'altra banda** (vegeu «El Bluetooth, que té tres maneres de dir-se») |
| `alarm` | rebot **turquesa** que deriva a verd | quan venç una alarma del rellotge, sigui de qui sigui; **interromp** |
| `error` | SOS **vermell** que deriva a taronja | quan el nucli escriu un error al registre (`E`), que és el que veu una persona quan la consola és tancada; **interromp** |

**I el respir fa el triple des de la 0.190.234** (l'amo: *«fes que l'animació dels leds de breath sigui el triple de llarga»*): quinze
segons per volta a l'arrencada, nou mil sis-cents a la ràdio i quinze el període de sèrie de `led.play`, perquè el gest de la casa és un.

**El respir del vidre no es toca**: la retroil·luminació mentre carrega segueix a quatre segons (`cfg.breathe_while_charging`), que és un
altre dibuix i un altre pany.

L'ordre mana: un **error** no el tapa una alarma, i una alarma no la tapa la ràdio. I els quatre
són **de l'app**: `led.system()` els llegeix, `led.system('alarm', {...})` els canvia i
`led.system('alarm', 'default')` hi torna a posar els del fabricant. La llum d'una màquina no és un
gust que el nucli es quedi.

- **El llum és del sistema i l'app el pren mentre viu.** Quan l'app se'n va, el que havia pres
  **es deixa anar i no es torna al color d'abans**: un llum que sobreviu a la seva app és energia
  gastada per ningú. Passa igual si l'app acaba sola, si la tanquen amb tres tocs o si mor.
- **Al Matrix la imatge és de l'app i són vint-i-cinc llums.** Un `led.pixel` li dona el llum
  sencer, i és una imatge i no un color: vint-i-cinc crides fan un frame. `led.set` la torna a
  pintar tota d'un color si l'app canvia d'idea, i el que no passa mai és que la imatge quedi
  encesa quan l'app marxa — en marxar s'apaguen **tots** els llums (docs/50, docs/75).
- **En una placa sense llum aquest pas no costa res**: `led.*` respon `E_UNSUPPORTED` i deixar anar
  el color no fa res, perquè no hi ha res per apagar (docs/30).
- **El sostre d'un canal no és sempre 255.** `led.caps().max` diu quin és el de debò: **255** al
  Lite i **20** al Matrix, que és el número que dona el fabricant perquè vint-i-cinc LEDs de 2020
  en una caixa tancada s'escalfen i es poden fer malbé. **El Lite no té cap sostre reduït pel
  fabricant** —un sol WS2812 a 255 és el que diu el seu full de dades—, però el **nivell per defecte
  de tot efecte és 20** igualment, perquè un llum que diu una cosa no ha de ser el més brillant de la
  taula. El sostre el fa complir **el sistema**, no el driver: una app que demani 255 al panell en
  pinta 20, i la shell ho diu quan s'hi passa (`led: 00ff00 (this board stops at 20)`). Una app que
  vol una rampa que arribi dalt de tot l'ha de comptar amb `max`, com fa `rainbow` —l'arc iris del
  Matrix, docs/40— (docs/50).
- **No cal fer res perquè es vegi**: el nucli el pinta a final de torn i només quan canvia. Un frame és
  una escriptura al fil i el llum també costa (docs/75).
- **Els nivells són fluixos a posta** (`level` per defecte de cada moment és el de la taula de dalt, i
  el d'una app és 255 si no diu res): un llum que diu una cosa no ha de ser el més brillant de la
  taula.
- Amb `sys.caps().led` una app sap si tot això existeix abans de demanar-ho, i l'exemple és l'app
  quin efecte juga i quant dura.

### El Bluetooth, que té tres maneres de dir-se

El Bluetooth no és una ràdio que treballa i prou: **pot tenir algú a l'altra banda i pot estar enviant-hi coses**, i són tres estats que una
persona vol distingir d'un cop d'ull (l'amo: *«Mentre el bluetooth funcioni a l'atom vull el led blau, si no te cap dispositiu associat vull
que el led faci l'efecte fade. Si hi ha dispositiu vull blau fix. I si s'envien dades m'agradaria que parpallejés»*). El llum els diu així,
tots amb **el mateix blau i el mateix nivell 48** del respir de la ràdio, perquè és el mateix llum i no dos blaus que calgui comparar:

| Estat | Què fa el llum | D'on ho sap |
|---|---|---|
| Bluetooth engegat i **ningú a l'altra banda** | el respir **blau** de sempre (`radio`) | `bt::radio_is_working()` i cap dispositiu |
| **Amb un dispositiu** (el teclat del BLE o un altaveu de l'A2DP) | **blau fix** (`EffectKind::kSteady`) | `bt::a_peer_is_there()` |
| **Passant-hi dades** (el so de la font A2DP) | **parpelleig blau** de 400 ms | el comptador de la font de so (`bt::data_calls()`) |

- **El parpelleig no és un estat, és el que passa mentre passa una cosa**: quan l'última mostra fa més de **quatre-cents mil·lisegons**
  que no es mou, el llum torna sol al blau fix, sense cap crida i sense cap temporitzador que algú hagi de cancel·lar (docs/50).
- **Va abans del `radio` del Wi-Fi**: si la xarxa també treballa mentre hi ha un altaveu enllaçat, el que una persona mira és
  l'aparell que hi té i no la xarxa que li ha tocat.
- **El Bluetooth es mira cada cent mil·lisegons i no trenta-tres cops per segon**: el respir és de nou mil sis-cents mil·lisegons i el parpelleig de
  quatre-cents mil·lisegons, o sigui que un frame cada cent el pinta igual de bé, i el que cal quan el llum està quiet és veure si el
  comptador es mou. És el que fa que el *fade* es vegi amb el Bluetooth engegat en una placa que no té res més a fer (docs/75).



## `env`

L'aire: **temperatura i humitat**, del SHT30 de la Paper, a la I2C interna que comparteix amb el
rellotge i la FRAM (docs/50). Una sola crida perquè la mateixa lectura dona les dues coses.

| Crida | Torna | Notes |
|---|---|---|
| `env.temperature[i]`, `power.temperature[i]`, `imu.temperature[i]` | taula de sensors | **El maquinari dit en magnituds i no en xips** (0.190.158, l'amo: *«el que vull es que sigui així precisament! no son àlies, son la base de com llistar i obtenir tots els dispositius ... env.temperature[0].read ... imu ... power»*). `env`, `power` i `imu` **no són xips**: són l'aire, l'energia i el moviment, o sigui que una app que diu `power.temperature[1]` no sap de maquinari — sap de què va el número. Cada magnitud és una taula d'objectes i **cada objecte és un sensor amb `read()`**: `env.temperature[1].read()` llegeix ara. Les taules hi són **sempre**, encara que siguin buides (`#env.pressure` és zero en una placa sense baròmetre), o sigui que no cal preguntar res abans. **Els índexs comencen a 1**, com tota taula de Lua, i **la identitat del sensor és `.id`**, que és el número que no depèn de la placa (vegeu la fila de sota) |
| `sensors.list()` | taula de `{id, kind, where, unit, read}` | **L'agregador**: tots els sensors d'aquesta placa, en ordre d'id i sense àmbit, per a la pàgina que vol «tot el que la placa mesura» (és el que fa Energy). Els objectes són **els mateixos** que pengen d'`env`/`power`/`imu` |
| `sensors.count([kind])` | enter | Quants n'hi ha, i quants d'una magnitud: `sensors.count('temperature')` és el «quants termòmetres té aquesta placa» de l'amo |
| `sensor:read()` | número o `nil, error` | La lectura. `nil, E_IO` si aquell sensor no contesta ara — que no és el mateix que no existir, i per això les taules buides ho diuen amb el seu compte |
| `sensor.id` / `.kind` / `.where` / `.unit` | — | `id` **0** temperatura ambiental, **1** temperatura de la cel·la, **2** temperatura del xip, **3** humitat ambiental, **4** voltatge de la cel·la, **5** voltatge de l'entrada, **6** voltatge del sistema, **7** corrent de la cel·la (**negatiu mentre alimenta la placa**), **8** corrent d'entrada, **9** càrrega de la cel·la (%). `kind` és la magnitud, `where` el lloc (`air`, `cell`, `chip`, `input`, `system`) i `unit` la unitat, amb el valor ja convertit: **V** amb decimals, **°C** amb un decimal, **mA** i **%** enters |
| `env.read()` | `{celsius, humidity}` o `nil, error` | Temperatura en **°C** i humitat **relativa en %** (0..100). **És un àlies** de `sensors.read(0)` i `sensors.read(3)` i es queda perquè res del que ja hi ha deixi de funcionar (0.190.157); el que les apps noves han de fer servir és `sensors`, que diu el mateix sense saber quin xip hi ha darrere |

- **`E_UNSUPPORTED` en una placa sense sensor** (els ATOM) i **`E_IO` si el xip hi és i no contesta**.
  Són dues coses diferents i una app les ha de poder distingir: la primera no canviarà mai, la segona
  pot ser un cable o un bus.
- **No torna zeros mai**: un zero és una temperatura i una humitat de debò, i inventar-lo faria que
  una app no pogués saber si el que llegeix és cert.
- **No és una promesa, i costa uns sis mil·lisegons.** El xip mesura quan se li demana i, mentre
  mesura, té la línia de rellotge agafada: el torn del nucli que fa la lectura dura això i prou. Més
  que una promesa per a un número que es llegeix un cop cada minut, i dit aquí perquè no sorprengui
  (docs/50). **Aquella espera l'ha de deixar passar el bus**: el driver de la I2C dóna tretze
  mil·lisegons de marge (0.10.1) i, amb el que porta de fàbrica —cent microsegons—, el xip es donava
  per mort i `env.read()` responia `E_IO` amb la placa sencera dient que no hi havia sensor (docs/50).
- **Dos CRCs** se supervisen abans de donar el número: una lectura amb el CRC creuat és una lectura
  que no ha passat i torna `E_IO`, perquè cap número és millor que un número fals.
- Una app que la llegeixi cada dos segons en té prou amb `env.read()` dins del seu bucle.

## `lora`: l'aire, i només mirar-lo (0.192.49)

La ràdio de LoRa del SX1262 de la T5 E-Paper S3 Pro: **un receptor i res més**. No hi ha cap porta de
transmetre en aquesta taula ni n'hi haurà —una ràdio que només escolta es pot deixar encesa sense permís de
ningú i no pot tapar la veu de ningú altre—, i per això el que una pàgina en pot fer és **buscar senyals**:
mesurar quanta energia hi ha a cada canal i, quan n'hi ha, provar de treure'n un paquet.

**En una placa sense el xip, la taula `lora` no hi és** (no és una taula amb totes les crides que tornen
`E_UNSUPPORTED`: la pàgina ho pot preguntar amb `lora == nil` abans de dibuixar un espectre).

| Crida | Torna | Notes |
|---|---|---|
| `lora.caps()` | `{present, min_hz, max_hz, min_sf, max_sf, chip}` | El rang del **xip** (150 a 960 MHz, SF5 a SF12) i el seu nom (`SX1262`). El que és legal en cada país no ho diu el driver: ho decideix qui la fa anar |
| `lora.begin()` | `true` o `nil, error` | Engega el xip —el rail, el reset, el repòs, la calibració de la imatge— i es pot cridar dues vegades. `E_IO` si el xip no contesta |
| `lora.frequency([hz])` | hertz | **On s'escolta**: sense argument contesta on és; amb un, hi va i torna el que el xip ha acceptat. Fora del rang del xip és `E_INVAL` i **no s'aproxima** |
| `lora.reception{...}` | `true` o `nil, error` | **Amb què s'escolta**: `sf` (5 a 12), `bw` (el codi del xip: **7 és 125 kHz**, 8 és 250 i 9 és 500), `cr` (1 a 4, o sigui 4/5 a 4/8), `sync` (**`0x34` és la paraula pública de LoRaWAN** i `0x12` la privada), `preamble`, `crc` i `invert`. Els camps que no es diuen es queden com estaven |
| `lora.listen([ms])` | `true` o `nil, error` | **Escoltar**: la ràdio es queda en recepció fins que arriba un paquet o passa el termini (`0` o res és per sempre). **No bloqueja**: qui mira és `lora.poll()` |
| `lora.sniff()` | `true` o `nil, error` | **Mirar quanta energia hi ha**, sense esperar cap paquet: recepció contínua i el nivell instantani del canal. És el que fa un escombrat |
| `lora.rssi()` | **dècimes de dB** | El nivell del canal que s'està escoltant: `-1043` és −104,3 dBm. És una lectura i no una mitjana |
| `lora.poll()` | taula del paquet o `nil` | **`nil` vol dir «encara no»** i no un error. El paquet porta `data` (la cadena dels bytes), `length`, `rssi` (dècimes de dB), `snr` (**quarts de dB**), `offset_hz` (el desplaçament del senyal), `hz`, `ms` i `crc`. **Un paquet amb el CRC malament també arriba** amb `crc = false`: una senyal que hi és i que no s'ha pogut llegir és informació i no un silenci |
| `lora.idle()` · `lora.sleep()` | booleà | El xip deixa d'escoltar, i el segon el posa a dormir. **No és el son de la placa**: calla la ràdio i el processador segueix |

- **Els números són els del xip i no una traducció**: l'RSSI arriba en dècimes de dB i l'SNR en quarts, i qui
  els ensenya els divideix. Una pàgina que arrodonís a l'entrada perdria el mig dB que separa dos nodes.
- **La finestra és del nucli**: `set_frequency` no recalibra la imatge si no es canvia de banda (el xip en té
  cinc de declarades), o sigui que un escombrat de setanta canals no en paga setanta.
- **Una ràdio òrfena es tanca sola**: si el xip està en recepció i l'intèrpret ja no hi és —una app que ha
  petat—, el torn del nucli el posa en repòs i ho diu una vegada al registre. Una pàgina que marxa també ho fa
  a `on_close`, però el sistema no hi confia.
- **Tres comptadors nous**: `lora.listen`, `lora.sniff` i `lora.poll` a `sys.stats()`, i només en una placa
  que tingui el xip.
- **L'emulador té un aire inventat i ho diu** (`docs/85`): tres nodes a 868,1, 868,3 i 868,5 amb SF9, SF7 i
  SF12, i una portadora contínua a 433,92 que no dona cap paquet, perquè una pàgina d'escombrat es pugui provar
  sense una placa a la mà.

## `a2dp`: la ràdio que envia so (0.200.75)

L'API exclusiva d'aquesta banda (l'amo: *«l'api exclusiva exposada a lua (que per ara només te aquest dispositiu)»*): la placa és
la **font** —el *source* d'A2DP— i un altaveu o uns cascos són el **receptor**, o sigui que el so surt de la placa i mai no hi
entra. És l'única taula d'aquest document que **no hi és a totes les bandes**: on no hi ha aquesta ràdio, `a2dp == nil` i una app ho
pot preguntar abans de dibuixar res (`lora` fa el mateix, i és el mateix motiu: una taula amb totes les crides que tornen
`E_UNSUPPORTED` és una taula que una pàgina ha de provar crida a crida).

| Crida | Torna | Notes |
|---|---|---|
| `a2dp.available()` | booleà | Si aquest build porta la font de so. **És el mateix que `a2dp ~= nil`** i existeix per a una app que vulgui preguntar-ho sense mirar el global |
| `a2dp.start([name])` | `true` o `nil, error` | **Encén la pila**: el controlador, Bluedroid, el GAP i la font. `name` és el nom amb què la placa surt a l'aire (el de la casa si no es diu). **Es pot cridar dues vegades** i la segona no fa res. `E_IO` amb el motiu del fabricant si no arrenca |
| `a2dp.stop()` | `true` | Apaga la pila sencera i deixa anar la memòria del controlador. El to i l'enllaç moren amb ella |
| `a2dp.on()` | booleà | Si la pila ja és encesa —el que fa que una app no l'encengui dues vegades— |
| `a2dp.scan([ms])` | `true` o `nil, error` | **Buscar aparells**: la consulta del Classic, cinc segons per defecte. **Torna de seguida** perquè el torn no es pot quedar cinc segons: qui vulgui la llista mira `a2dp.state()` fins que ja no és `searching` i llavors demana `a2dp.devices()`. La durada va en graons d'1,28 s, que és la unitat de l'aire |
| `a2dp.devices()` | taula de `{address, name, rssi}` | El que ha contestat, amb l'adreça `aa:bb:cc:dd:ee:ff`, el nom (buit si l'aparell no el diu) i el senyal en dBm. **L'índex de la fila és el que es passa a `a2dp.connect`**, o sigui que la llista i la tria no poden discrepar. Cada `scan` buida la llista |
| `a2dp.connect(què)` | `true` o `nil, error` | **Lligar-s'hi**: el número d'una fila de `a2dp.devices()`, el nom d'un aparell o la seva adreça. Tres maneres i una sola porta, perquè el que escriu un guió no és el que tria una fila. L'aparellament el fa la pila (Just Works: un altaveu no té teclat per posar-hi un PIN) |
| `a2dp.disconnect()` | `true` | Tanca el canal i l'enllaç. L'aparell segueix aparellat a la NVS i el proper `connect` no torna a demanar res |
| `a2dp.connected()` | `true, nom` o `false` | Si hi ha un altaveu lligat, i el seu nom |
| `a2dp.state()` | `estat[, adreça]` | La paraula de l'estat —**`off`, `idle`, `searching`, `connecting`, `ready` o `sending`**— i, quan n'hi ha un, l'adreça de l'aparell |
| `a2dp.tone(hz[, ms])` | `true` o `nil, error` | **Fer-lo sonar**: una ona quadrada a aquesta freqüència, per a aquests mil·lisegons. **Sense `ms` el to no s'acaba sol** i qui el para és `a2dp.silence()`. `E_INVAL` si la freqüència no és entre 1 Hz i la meitat del ritme, i `E_IO` si no hi ha cap altaveu lligat |
| `a2dp.silence()` | `true` | Callar. **El to també calla sol quan l'app que el va fer sonar ja no hi és** (vegeu més avall) |
| `a2dp.playing()` | booleà | Si hi ha un to sonant en aquest moment. Un to amb `ms` s'apaga sol quan s'acaba, i això és el que ho diu |
| `a2dp.volume([percent])` | el volum, 0 a 100 | **El nivell que hi ha dins les mostres**, no el botó de l'altaveu —aquest build no porta AVRCP i no pot moure'l—. Sense argument contesta el que hi ha; amb un, el posa. **Es desa al magatzem** com el commutador del Bluetooth, o sigui que sobreviu a un reinici, i el 100 % es queda una mica per sota del fons perquè un to quadrat a tot el recorregut retalla. `E_INVAL` fora de 0 a 100 |

- **El to el compon el driver i no l'intèrpret**: la pila crida el seu ompliment de buffer des de la **seva** tasca i entrar a
  Lua des d'allà seria demanar-li al torn una cosa que la tasca de la ràdio no pot esperar. El que fa una app és dir «440 Hz
  durant dos segons» i seguir amb la seva vida; el que sent l'altaveu és el que compon el driver, i qui el mesura és
  `sys.stats()`.
- **Una ràdio no queda mai xiulant en un saló buit**: si l'app que va fer sonar el to mor, es mata o la seva pàgina marxa, el
  torn del nucli el calla i ho diu una vegada al registre. Una app també ho fa a `on_close`, però el sistema no hi confia
  (`kernel::a2dp::poll`).
- **L'estat el mana la pila i no l'app**: `ready` vol dir que hi ha un aparell lligat i el canal obert; `sending` que el so hi
  corre. Una app que vulgui esperar l'enllaç mira `a2dp.state()` amb `sys.delay`, que és el que fa `speaker`.
- **Al prompt, `bt` canvia de costat**: en aquesta banda `bt` és el mateix command amb la font de so a dins —`bt on`, `bt off`,
  `bt scan`, `bt devices`, `bt connect`, `bt disconnect`, `bt tone`, `bt silence`, `bt volume [0-100]` i `bt play <name> [tempo]`— i **un
  `bt sink` és una
  negativa amb el motiu**, perquè aquest build no porta el receptor (docs/50). **`bt play` llegeix la melodia d'un fitxer**
  (`/apps/<name>/res/tune.txt`, una línia `<nota> <setzens>`) i la deixa al driver, que la camina la tasca del so: el prompt no s'espera
  vuit segons, i la mateixa dada la llegeix l'app que la vulgui tocar (docs/30, docs/50).
- **Les dues apps que la fan servir** són `speaker` (buscar i lligar) i `tones` (fer sonar), totes dues de shell i sense
  pàgina: el que una persona llegeix és el port (docs/40).

## `ui`

La vista de l'app: **el seu propi canvas**, i el moment en què demana al sistema de posar-lo al vidre.
El vidre té un sol buffer i és del sistema; l'app dibuixa al seu, i `ui.present` és l'única cosa que el
fa arribar a la pantalla. **El sistema no dibuixa mai la pàgina d'una app** —ni splash, ni netejar quan
una app marxa—: cada app decideix **què** es dibuixa, amb **quina qualitat** i **quan** (docs/50).

L'únic que el sistema pinta són **les 48 files de dalt**: la barra amb l'hora, el títol de l'app i la
càrrega, que no és de cap app (docs/50, «La barra del sistema»). Per això la vista d'una app comença a
la fila 48 i `ui.caps().y` ho diu.

**I les 48 files poden ser de l'app** (0.136.0, docs/46 D1): `ui.full_screen(true)` demana al sistema de
quedar-se tota la pantalla, i el sistema li dona —la vista passa a **540 × 960** i comença a la fila 0, i
la barra s'amaga i no es torna a pintar fins que la pàgina deixa de ser sencera—. El sistema li diu la
mida nova amb `on_resize`, que és el mateix ganxo d'un gir. **La sortida no és de l'app**: tres tocs
seguits sobre el vidre són del sistema, que se'ls queda de la cua abans que l'app els llegeixi, i tornen a
posar la barra i la vista de tothom. I **una app que s'acaba torna el vidre** —per les bones o perquè mor—,
perquè la pàgina següent i la barra no són seves per quedar-se-les.

| Crida | Torna | Notes |
|---|---|---|
| `ui.caps()` | `{width, height, levels, x, y}` | La grandària de la **vista**, els seus nivells (16) i **on està** dins del vidre. L'alçada és **el que queda sobre el teclat** mentre la banda és al vidre (0.84.0) |
| `ui.clear(level, [mode])` | `true` o `nil, error` | Tota la vista d'un nivell. **I els controls que hi havia es tornen a dibuixar** (0.186.0): el paper de la vista se'n duu la tinta de tots ells, i el sistema els demana el dibuix com fa amb un forat a la pàgina —abans, el control que no havia mogut la seva caixa no tornava mai i la pàgina es quedava sense ell (el botó `New` del `2048`, docs/45, docs/90)— |
| `ui.rect(x, y, w, h, [level], [mode])` | `true` o `nil, error` | Un rectangle; `level` per defecte 0 (negre) |
| `ui.pixel(x, y, [level], [mode])` | `true` o `nil, error` | Un píxel |
| `ui.invert(x, y, w, h, [mode])` | `true` o `nil, error` | **Gira una caixa: la tinta es torna paper i el paper tinta**, nivell a nivell (el 5 es torna 10), que és el dibuix que diu «aquest és el que respondrà» en aquest vidre (0.178.0). És una primitiva i no una manera de pintar perquè el que es gira és **el que ja hi ha**: el paper d'una imatge, els seus grisos i la lletra del mig (docs/92) |
| `ui.present([mode])` | `true` o `nil, error` | **El sistema compon** el que ha canviat al buffer del vidre i demana el pintat. Sense `mode` **el sistema tria la qualitat de la pàgina** (0.179.5): `gl16` —setze nivells i cap flaix— i `gc16` quan el panell ja ha rebut tantes passades que li queda fantasma; **una qualitat que l'app va nomenar en un dibuix es respecta**. Amb `mode`, tot el que està pendent es pinta amb aquesta i prou —**en les seves caixes**, perquè dues caixes que no es toquen no es converteixen en una de sola que també cobreix l'aire del mig (0.179.57, docs/50)—. **Si el panell diu que no perquè encara mou la tinta del pintat anterior, la pàgina no es perd** (0.118.2): queda pendent i el sistema la torna a demanar tot sol quan el vidre la pot prendre, o sigui que un `nil` aquí **no** vol dir que la pàgina no s'arribarà a veure mai (docs/50, docs/92 §33) |
| `ui.damage()` | número | Quantes regions esperen un `present` |
| `ui.forget_damage()` | `true` o `nil, error` | **El que s'ha dibuixat no deu res al vidre** (0.200.54, l'amo: *«l'epub no hauria de mostrar res i l'usuari no notaria res»*): buida el dany de la pàgina **i el de tots els controls que hi ha a dins**, amb el dibuix que cada un encara devia —un control nascut en aquesta pàgina porta `needs_draw`, i sense això el primer `present` el dibuixaria i marcaria la seva caixa—. És el que fa una **tornada silenciosa** (docs/46, docs/60): l'app compon la pàgina —el buffer ha de dir la veritat, o la caixa següent compondria un forat— i el que hi ha al vidre ja és aquesta mateixa pàgina, o sigui que presentar-la seria una passada sencera per tornar a deixar-hi el mateix dibuix. **No és per a qualsevol app**: la que ho diu és la que sap que el vidre encara és seu (docs/50) |
| `ui.present_over()` | `true` o `nil, error` | **El present d'un arrencament** (0.189.38, l'amo: *«així es queda l'splash amb la barra de progrés que creix mentre l'app carrega completament»*): l'app ha posat una imatge al manifest, el sistema ha rentat el vidre amb ella i **deu la pàgina sencera**, i aquest deute és el que la fa fora. Aquesta crida posa al vidre **les caixes del que l'app ha dibuixat** —la barra de progrés, i prou— damunt de la imatge i **deixa el deute sencer**, o sigui que la pàgina de l'app arriba tota amb el `ui.present()` del final. Amb una pàgina que no es deu fa el mateix que `ui.present()`, i amb una targeta del sistema a sobre val la regla de la targeta (no hi puja res). **Una app que no paga mai el deute no ensenya mai la seva pàgina** (docs/50) |
| `ui.title(text)` | `true` o `nil, error` | El títol que surt **a la barra del sistema**. **No fa falta per posar-hi el nom de l'app**: el sistema ja hi escriu el `title` del `manifest.json` quan obre l'app. La crida és per dir-hi **una altra cosa** i per un motiu concret — el lector hi posa el llibre obert, el rellotge de fitxatge hi posa el dia— |
| `ui.rotation([degrees])` | el gir actual | **Gira la pàgina sencera**: 0, 90, 180 o 270. El vidre, la barra i els dits giren amb ella, i l'app rep `on_resize` amb la mida nova. **No es desa**: el gir que una persona tria es diu amb la comanda `rotate` (0.190.281) i és el que la pàgina del dia té a l'arrencada; una app que en demani un per a ella el torna al comiat (ho fa `btkbd`) |
| `ui.full_screen([on])` | si té la pantalla sencera, amb argument; `true` o `nil, error`, sense | **La pantalla sencera** (0.136.0): la barra de les 48 files marxa i la vista és tot el vidre, `540 × 960` des de la fila 0, i l'app rep `on_resize`. Sense argument només respon si la té (la mateixa forma que `ui.rotation`). **El camí de tornada és del sistema i no de l'app**: tres tocs seguits al vidre tornen la barra, l'app no els sent mai i només rep `on_resize` amb la mida de tornada; i una app que s'acaba —per les bones o per un error— torna el vidre tota sola. **Mentre una app d'administrador té la pantalla bloquejada, tornar-la és refusat amb `E_PERM`** i els tres tocs no hi són (vegeu `admin`, 0.189.99) |
| `ui.idle()` | booleà | Si el pintat anterior ha acabat. **No diu que sí abans que el motor hagi tingut temps de marcar-se ocupat**, o sigui que es pot preguntar de seguida després del `present`. **I és el moment en què el sistema pinta el que el panell li va refusar** (0.118.2): esperar aquí una pàgina que no ha pujat és la manera de veure-la arribar (docs/50) |
| `ui.resize(w, h)` | `true` o `nil, error` | Una vista d'una altra mida: el sistema en fa una altra, blanca, i crida `on_resize` |
| `ui.splashes()` | taula de paraules | **Els moments d'aquest build**, en l'ordre del sistema: `boot`, `poweroff`, `reboot`, `charging`, `sleep`, `lowbatt` i `oops` (0.183.0). És la mateixa llista que dona `splash` al prompt, o sigui que una pàgina no pot nomenar un moment que el sistema no té (docs/50) |
| `ui.splash(word)` | `true` o `nil, error` | **La imatge d'un moment al vidre** (0.183.0): el panell sencer es renta i el dibuix va al mig, a la seva mida i sense escalar, sobre **la pàgina que demana la seva vora** (`/res/splash/<word>.png`). Amb un camí (`/res/x.png`) és qualsevol imatge, i `'hide'` torna el vidre a paper. **Pinta fora de la pàgina**: la vista de l'app no canvia, i el camí de tornada és de l'app —donar la pàgina i tornar-la a fer, o marcar-la sencera— perquè el sistema no té res a repintar-hi; la barra del sistema torna amb la primera pàgina que es presenti (docs/50, docs/90) |
| `ui.canvas(w, h)` | **un objecte** o `nil, error` | Un control **amb vista pròpia**: un buffer i un lloc, que el sistema compon amb la resta quan l'app fa `ui.present` (vegeu a sota) |
| `ui.control(w, h)` | **un objecte** o `nil, error` | Un control **sense vista**: un marc amb fills que **no costa cap píxel** i que pinta al canvas que el conté, tallat al seu marc. Una graella, una caixa o un espaiador són això; amb `focusable = true` també entra al recorregut del dial i del tàctil, amb `on_activate` com a clic |
| `ui.map(w, h)` | **un objecte** o `nil, error` | **El mapa, un control del sistema** (1.1.30): els trossos de la targeta, el zoom, el mig i tot el que hi va a sobre —el carrer d'una cerca, la gota, la destinació, la persona, l'escala, els quadres del cantó i la càpsula de la cerca— **els dibuixa el nucli** (`kernel/mapview.cpp`), i el control no guarda res del dibuix: el que hi ha al vidre és el que diuen els seus camps. **La cua dels trossos, en canvi, sí que és
seua** (12/12): `map:pump()` baixa el que falta i la pàgina només llig els números. Vegeu § el mapa |
| `ui.label(w, h)` | **un objecte** o `nil, error` | Un control **sense vista** que és una línia de text: fons, color, cara, alineació i retall amb `...` (vegeu a sota) |
| `ui.button(w, h)` | **un objecte** o `nil, error` | Un control **sense vista** amb fons i vora que pot tenir un fill; el fill es posa amb `button:add` i es talla al marc del botó. **`framed`** (0.185.0) el deixa **sense vora i sense ombra**: el paper de la seva pàgina és la seva cara i la tinta és només el contingut, i **`icon`** (0.185.0) hi posa **una marca del sistema** en lloc de la paraula —`back`, `close`, `settings`, `reboot`, `poweroff`, `deepsleep` (la lluna, 0.189.25), `home`, `lock`, `bluetooth`, `wifi`, `gps`, les dues dels jocs, `pause` i `play` (0.192.26), i **les dues de l'app de dibuix**, `bucket` (el poal de pintura) i `brush` (el pinzell gros) (0.192.47), i **les tres de la botiga**, `trash` (la paperera), `thumb` (el polze amunt) i `upgrade` (els dos xevrons enlaire) (0.200.0), i **el més**, `plus` (1.1.46), que és el joc sencer de vint de `tools/iconart.py`—. **És enfocable i clicable** amb el dial i amb el tàctil (vegeu a sota) |
| `ui.checkbox(w, h)` | **un objecte** o `nil, error` | Un control **sense vista** que és una fila: **la càpsula d'un interruptor** a l'esquerra —el caràcter `U+F204`/`U+F205` del clipart, que és **plena de blanc amb el botó a l'esquerra** quan està apagada i **tota negra amb el botó foradat a la dreta** quan està encesa— i el lloc de les paraules, que són un fill. **És enfocable i clicable**, i el clic **gira l'estat** i avisa amb `on_change` (vegeu a sota) |
| `ui.progress(w, h)` | **un objecte** o `nil, error` | Una **barra**: fons, pista i el tros fet, tot del sistema. `value` és 0 a 100 i **un negatiu és «encara no ho sé»**. **No és enfocable** (3/11, 0.69.0) |
| `ui.slider(w, h)` | **un objecte** o `nil, error` | **Un número que mouen el dial i el dit**: la pista, el botó i el número amb la seva unitat (`suffix`). **És enfocable**: les fletxes canvien `value` de `step` en `step` i l'app ho sap per `on_change(self, value)`. **Des de la 0.117.0 cal entrar-hi amb el botó central** (`editing`): fora, les fletxes segueixen caminant el dial; dins, són el número, i el centre les torna al sistema (3/11, 0.69.0, 0.117.0). **I des de la 0.192.34 un dit al tub hi posa el número on ha caigut**, que és l'única manera de moure un slider en una placa amb vidre i sense dial —l'app ho sent igualment per `on_change` i el control **no** entra en `editing`— (docs/90) |
| `ui.row(w, h)` | **un objecte** o `nil, error` | **Una fila de llista**: `title` a l'esquerra, `detail` a la dreta, `subtitle` a sota i el filet del separador. `marked` la inverteix. **No és enfocable** (3/11, 0.69.0) |
| `ui.panel(w, h, [flow])` | **un objecte** o `nil, error` | **El VBox o l'HBox de la pàgina**: `'vertical'` (per defecte), `'horizontal'` o `'overlay'`, amb `padding` i `gap`. Els fills es posen amb `panel:add(child)`, i cada cel·la diu **el seu percentatge del box amb `child.share`** (0.103.0) o la seva part del lloc lliure amb `child.weight` (3/11, 0.70.0). **`panel.background` no el pinta** —un panel és el lloc que col·loca, no una caixa opaca—: el paper d'una vista és un `ui.label` amb `background` (0.192.40) |
| `ui.tabs(w, h)` | **un objecte** o `nil, error` | Una **tira de pestanyes**: `items` (un array de paraules, vuit com a molt) i `index` (1 a n, i 0 = cap). **És enfocable, amb una parada per pestanya**: les fletxes van d'una pestanya a la següent, el centre tria la del cercle i `on_change(self, index)` avisa; `focus_index` diu quina té el cercle (3/11, 0.70.0 i 0.99.0). **I el cercle segueix la pestanya triada** (0.192.49): quan una app posa el focus a la tira (`ui.focus(tabs)`), la inversió va a la pestanya que `index` diu i no a la primera parada del dial, que és el que feia que una pàgina digués una cosa i n'ensenyés una altra (trobat a l'app `lora`). `focus_index` també s'escriu, per a una app que vulgui el cercle en una altra pestanya que la triada. **I una tira que es pot tancar** (0.161.0): amb `closeable = true` cada pestanya porta una **`X` a la dreta, centrada verticalment**, i `tabs:tap(x, y)` diu què ha fet el dit —si era una creu crida **`on_close(self, index)`** i és l'app qui allibera el que hi havia darrere— i `on_change` si era el mot d'una pestanya |
| `ui.tree()` · `ui.tap(x, y)` · `ui.poke(c, what)` · `ui.swipe(dx, dy)` · `ui.key(name)` | taula · taula o `nil, error` · `true` o `nil, error` · `true` o `nil, error` · `true` o `nil, error` | **La pàgina mirada de fora** (0.200.5): `ui.tree()` torna tots els controls —`n`, `kind`, `slot`, `x`, `y`, `w`, `h`, `text`, `title`, `focused`, `focusable`, `parent` i el control mateix— del pare als fills; `ui.tap(x, y)` prem el control més fondo d'aquell punt que té `on_click`, com faria el dit; `ui.poke(c, what)` envia `'click'`, `'press'`, `'release'` o `'focus'`; **`ui.swipe(dx, dy)`** posa un `drag` a la cua del vidre i mou les pàgines que només llegeixen `touch.gesture()`; i **`ui.key('centre' | 'up' | 'down')`** prem una tecla de la placa pel camí del dial i `on_button`. Les cinc són **Lua damunt de l'arbre i de les dues portes del sistema** (`touch.feed` i `button.press`) i no funcions del nucli: el que han de cridar ha de córrer dins la VM de l'app, que és on el crida el dit (docs/30, docs/90) |
| `ui.focus(control)` | **res** | **On és el dial**: l'app el posa en un control seu quan la seva pàgina s'ha tornat a construir i el que hi havia ja no hi és. Sense això la volta comença al primer control de l'arbre —la tira de pestanyes— i les fletxes canvien la pestanya per sempre (7/11, 0.97.4). Un control que no es pot enfocar no fa res |
| `ui.dots(w, h)` | **un objecte** o `nil, error` | **El paginador del sistema**: `pages`, `current`, `level` (la tinta, 0 per defecte) i `background`, amb la bola de la pàgina on ets plena i més gran (25) i les altres d'anella (19), unides per un pal de 3 (0.94.1); si les pàgines no hi caben, la finestra de les que hi caben i **tres boles més petites a cada cap** que no arriba (0.139.0). **No és enfocable**, i amb una sola pàgina dibuixa el seu paper i cap bola (0.176.0). **La caixa del disseny és de 37** (la bola de 25 i dotze d'aire a sota) i una caixa més baixa encongeix tota la tira amb el mateix factor: **el peu d'una llista i el d'una graella li demanen sempre aquesta caixa**, o sigui que el paginador és el mateix a tot arreu (0.176.0, docs/92 §27). **Accepta fins a 512 pàgines** (0.138.0): abans eren un byte amb un topall de 32, i un capítol d'un llibre en té més |
| `ui.list_entry(w, h)` | **un objecte** o `nil, error` | **Una fila d'una llista que l'app construeix** (0.104.0): paper, tinta, separador, `marked` i focus, i el contingut és un fill |
| `ui.grid_entry(w, h)` | **un objecte** o `nil, error` | **Una cel·la d'una graella que l'app construeix** (0.105.0): el mateix control que `ui.list_entry` sense la línia del separador, i el contingut és un fill (una icona amb el seu nom, un box de dues cel·les, una imatge) |
| `ui.list(w, h)` | **un objecte** o `nil, error` | **Files en pàgines i mai scroll**: `items` (una llista de taules amb `title`, `detail` i `subtitle`, o de cadenes, que són el títol), `row_height`, `page` i `marked` (la fila triada de tota la llista, 1 a n, o 0). **El peu és el paginador del sistema** (0.174.2, el mateix dibuix de `ui.dots` i **amb la mateixa caixa de 37 i la mateixa tinta que el control**: bola de 25, anelles de 19 i el pal que les enfila) i va **al fons de la caixa, el més avall que pot estar** (0.183.2, l'amo: *«el paginador ha d'estar el mes avall possible del control per deixar el màxim d'espai a les entrades»*), i **les fletxes del dial canvien la pàgina** amb `on_page(self, page)` (3/11, 0.71.0; la caixa del disseny des de 0.176.0). **Un dit que camina de costat —també la passa, i una passa més enllà de l'última fila visible també** (0.179.4; **el costat i prou**, 0.188.5; **la dreta és la pàgina anterior i l'esquerra la següent**, 0.189.1), i **el gest és de la llista on el dit va caure** encara que el dit surti de la fila (0.183.2) |
| `ui.textbox(w, h)` | **un objecte** o `nil, error` | **Una línia on es tecleja**, amb el cursor de bloc: `text`, `cursor` (quants bytes hi ha abans del cursor), `caret` (el bloc, que **neix apagat**: el sistema l'encén a la caixa que té el focus i el fa parpellejar; l'app el llegeix), `mask` (puntets en lloc de lletres), `color`, `scale`, **`keyboard`** (`'alpha'` per defecte o `'numeric'`), **`readonly`** (una pàgina que es llegeix i no s'escriu: el cursor hi és i el teclat no puja mai, 0.116.0), **`framed`** (si el control té vora; `false` la deixa fora i el paper de la pàgina arriba a la vora, 0.116.0) i **`clear`** (el botó de la creu que buida la caixa, **posat per defecte**; `false` el treu, 0.184.0). **Des de la 1.1.81 un dit que arrossega sobre la caixa mou el cursor** a raó d'un caràcter cada dotze píxels de camí: com que la finestra del text seguix el cursor, això és el que permet recórrer una línia que no cap —dit a l'esquerra es veu el principi de la frase i dit a la dreta el final—, que en una placa sense botons no tenia cap altra porta. **És enfocable** (3/11, 0.72.0, 0.91.0, 0.92.0, 0.116.0) |
| `ui.keyboard()` | **un objecte del sistema** | **El teclat, que no és un control**: `kb.target = box` (on escriu), **`kb.learning`** (1.1.69: el mode d'aprendre de la banda de la mà —el que es dibuixa no s'escriu i és una mostra—, que també es canvia des del `Settings` de la banda), **`kb.teach = 'a'`** (la lletra que una pàgina d'entrenament està ensenyant, `''` per tornar a preguntar amb els candidats), **`kb.write = false`** (1.1.74: el dibuix es llig i **no** s'escriu a la caixa —el resultat queda a `kb:ink()` amb un `seq` que creix per cada lletra llegida—, que és el que vol una pàgina que jutja el que s'ha dibuixat), **`kb:clear()`** (1.1.75: el traç es tira —el caixa de la tinta, la línia de la banda, la tira de candidats i la lectura que la pàgina esperava—, per a una persona que veu que el que ha dibuixat no és la lletra) **, **`kb.keep`** (1.1.76: la banda és el paper de la pàgina —el focus que se'n va a un botó de la pàgina no la tanca ni oblida la caixa—, i **des de 1.1.80 la pàgina tampoc queda en pausa mentre la banda és a sobre**: una pàgina que llig el que la banda ha llegit i pinta la seua vista entre dos traços ha de seguir girant, i eixa és la diferència amb una app que s'anima davall d'un teclat que algú està fent servir) i **`kb:ink()`** (l'últim dibuix: `any`, `text`, `strokes`, `points`, `ms`, `distance`, `side`, `seq` i `cells`, la quadrícula de dotze cel·la a cel·la), `kb:show('alpha'\|'numeric')` (exigeix una caixa de text), `kb:hide()`, `kb:height()` (la banda que pren) i `kb:visible()`. El teclat **pinta el sistema**, no l'app; des de 0.83.0 és un QWERTY de minúscules amb majúscules, barra d'espai i icones, i la banda fa quatre files en els dos jocs. **Des de 0.84.0 la vista de l'app és el que queda sobre la banda** (`ui.caps().height` baixa a 656 i l'app rep `on_resize`). **Des de 0.91.0 segueix el focus**: un dit sobre una caixa que pren tecles (una que no sigui `readonly`) obre la banda i la caixa passa a ser el target; un dit fora la tanca (3/11, 0.72.0, 0.91.0). **Des de 0.107.0 les tecles fan 64 píxels d'alt** i la lletra ocupa l'alçada de la tecla, i el backspace té la icona del seu símbol |
| `ui.dialog(w, h)` | **un objecte** o `nil, error` | **Una targeta sobre la pàgina**: `title`, `text` (que **s'ajusta** en línies i no es talla), `note`, `accept` i `cancel`, `emphasis` (la porta que s'inverteix: 0 cap, 1 el cancel·lar, 2 l'acceptar) i `choice` (la porta on és el dial). El dit tria la porta que toca; el centre prem `on_accept`/`on_cancel` (3/11, 0.73.0) |
| `ui.sparkline(w, h)` | **un objecte** o `nil, error` | **La forma de les últimes mostres**: una barra per mostra (la més vella a l'esquerra), l'alçada contra **el pic de la finestra**, i `top` per a una segona sèrie que és part del mateix total (es dibuixa buida). No és enfocable (3/11, 0.74.0) |
| `ui.chart(w, h)` | **un objecte** o `nil, error` | **Una sèrie en el temps, amb escala i hores** (0.189.144): `values` (els números, el més vell primer), `times` (el minut del dia de cada un, **negatiu quan la placa no té rellotge**), `suffix` (el que s'escriu després dels tres números, `'%'`), `scale` (el pas dels números), `min`/`max` (el **rang físic** de la sèrie, zero i cent per defecte), **`decimals`** (0, 1 o 2: el valor arriba multiplicat per la potència de deu que diu aquest camp, 0.189.169), **`left`/`right`** (els dos textos de l'eix, que són de l'app perquè una hora no és una data), **`gap`** (els minuts de forat, `60` per defecte —sis mostres d'un registre de deu minuts— i **`0` = no n'hi ha cap**, que és el que demana una sèrie ja aprimada) i **`span`** (0.192.50: la finestra que no es mou, en les mateixes unitats que `times`; `0` és la de les mostres i un número fa que la corba camini), i els dos tons. Dibuixa el marc, tres guies amb el seu número a l'esquerra, la línia pels punts, el quadrat de l'última mostra i les dues puntes de l'eix; **cent noranta-dues mostres com a molt** (0.192.60, que són mitja hora a deu segons i no els quaranta-vuit de la 0.189.144) i la línia es talla on el registre té un forat. **No és enfocable**. **I la lletra dels números** (0.200.38): `face` és l'objecte que torna `ui.load_font` —el mateix que `cv:font(f)`— i `nil` torna a la del sistema; la mida la diu `scale` (1 a 8) i amb les dues coses un gràfic es llegeix de lluny (docs/30, docs/90) |
| `ui.pie(w, h)` | **un objecte** o `nil, error` | Un **pastís de quatre porcions com a molt**: `slices` (valors; els angles surten de la suma) i el to més fosc; els altres tres són quatre passos més enllà, que és com l'app pot dibuixar-ne la llegenda (3/11, 0.74.0) |
| `ui.month(w, h)` | **un objecte** o `nil, error` | **Un mes de calendari**: `year`, `month` (1 a 12), `selected` i `today` (un dia del mes, o 0), `weekdays` (set noms curts, que són cosa de l'app **i van de dilluns a diumenge**), **`marks`** (la llista dels dies que porten un punt, 0.189.171), `color`, `dim` i `scale`. Set columnes i **sis setmanes sempre**; el triat s'inverteix **mentre les tecles s'usen** (és el cursor) i el d'avui porta una anella arrodonida. Les fletxes caminen els dies i el centre tria amb `on_pick(self, day)` (3/11, 0.75.0). **Des de la 0.170.0 la primera columna i els noms giren amb `time.week`** i el febrer té els dies que digui el calendari |
| `ui.menu(w, h)` | **un objecte** o `nil, error` | **El menú contextual**: una targeta d'opcions sobre la pàgina. `items` (un array de paraules, o de taules amb `label`, `tag`, `hidden` i `primary`, dotze com a molt), `index` (l'opció on és el dial, 1 a n), `title`, `color`, `dim` i `scale`. **Una opció que l'app no pot fer ara s'amaga** (`hidden`) i no es mostra morta; la de `primary` porta **un filet d'un píxel** i la del dial és una **banda de tinta d'extrem a extrem** (0.177.0: era una tecla amb relleu i la primària s'invertia). Les fletxes salten les amagades i el centre, o un dit, tria amb `on_pick(self, index)` (3/11, 0.76.0). **És una targeta** (0.192.39): la pàgina del darrere no rep el dit i un toc fora el tanca per `on_cancel` |
| `ui.menu_bar(w, h)` | **un objecte** o `nil, error` | **Una barra de menús**: `items` (fins a cinc títols; cada un `{title=..., items={...}}`), `open` (el títol desplegat, 1 a n, o 0), `index` (l'entrada on és el dial), `bar_height`, `color`, `dim` i `scale`. Una entrada és una paraula, `{label=, checked=, enabled=}` o `'-'` per a una línia — **amb `checked` l'entrada porta la caixa, plena o buida, i sense el camp no en porta**. **Una elecció crida `on_pick(self, title, entry)` i el sistema plega el menú** (3/11, 0.77.0) |
| `ui.textbox_multiline(w, h)` | **un objecte** o `nil, error` | **Un camp de diverses línies**: `text`, `cursor` (bytes abans del cursor), `caret` (el bloc, que neix apagat com el de la caixa d'una línia), `wrap` (si les línies llargues es parteixen), `top` (la primera fila que es veu, o `-1` perquè la trii el cursor), `color`, `background`, `border`, `scale`, **`keyboard`** (com el d'una línia), **`readonly`** (es llegeix i no s'escriu: el cursor hi és i el teclat no puja, 0.116.0) i **`framed`** (amb vora o sense, 0.116.0); **`box:rows()`** diu quantes files s'hi veuen i **`box:lines()`** quantes en té el text. **Si el text no hi cap, el cantó dret és una barra de desplaçament** que el dit mou si l'app ha registrat el gest amb `on_swipe`. **Retorn escriu un salt de línia** i el dit posa el cursor on toca (3/11, 0.78.0, 0.88.0, 0.91.0, 0.92.0, 0.116.0) |
| `ui.picker(w, h)` | **un objecte** o `nil, error` | **El desplegable d'una tria** (0.189.102): la targeta del sistema amb `title`, `items`, `index` (1..n, 0 = cap) i `page` (1..n, 0 = la del triat), les files d'una pàgina amb les columnes que demana el text més llarg, i **dues claus al peu** que giren la pàgina. El dit, el dial i el centre són seus: una fila tria (`on_pick`), una clau gira i **no tria**, i el centre tria on és la banda |
| `ui.selector(w, h)` | **un objecte** o `nil, error` | **Un camp que s'escull i no s'escriu**: `label` (la pregunta, en el to `dim` i petit), `items` (les opcions), `index` (**la triada, 1 a n, i 0 = cap**, que és un estat de debò), `empty` (com es diu «cap» en la llengua de l'app) i `choosing` (si la llista és a sobre, que inverteix només la columna de la fletxa). **La llista no és al control**: el dit o el centre disparen `on_open(self)` i l'app hi posa un `ui.menu` (3/11, 0.79.0) |
| `ui.notification_bar(w, h)` | **un objecte** o `nil, error` | **La banda dels avisos**: `items` (cada avís és una paraula o `{title=, text=}`, **el més nou al final**), `color`, `dim`, `background`, `border` i `scale`. Les targetes s'apilen cap amunt amb **la més nova a baix**, tres com a molt; el que no hi cap **no es perd**: es compta amb un `+N`. La creu dispara `on_close(self, item)` i la targeta `on_pick(self, item)` (3/11, 0.80.0) |
| `ui.icon_grid(w, h)` | **un objecte** o `nil, error` | **Una graella de cel·les amb pàgines**: `items` (una paraula, o `{label=, mark=}`, on `mark` és la paraula curta de la caixa de la icona), `index` (la cel·la on és el dial, 1 a n, o 0), `marked` (la triada, que s'inverteix), `columns` (0 = el control decideix per l'amplada), `color`, `dim`, `scale` i `lines` (**les línies que pot fer un nom, 1 per defecte i 0 per al text sencer**, 0.200.67). **La pàgina segueix el cursor** i les fletxes caminen les cel·les; el centre i el dit trien amb `on_pick(self, index)` (3/11, 0.81.0). El peu és el **paginador del sistema** i **un dit que camina de costat passa la pàgina** (0.175.0; el costat i prou, 0.188.5, docs/30; **la dreta és la pàgina anterior i l'esquerra la següent**, 0.189.1). **El cursor l'escriu el sistema** quan una cel·la pren el cercle (0.179.4) |
| `ui.frame(x, y, w, h, [level], [mode])` | `true` o `nil, error` | El **voltant** d'una caixa, d'un píxel, i el mig sense tocar |
| `ui.line(x0, y0, x1, y1, [level], [mode])` | `true` o `nil, error` | De punt a punt |
| `ui.circle(cx, cy, r, [level], [mode])` | `true` o `nil, error` | La **línia** del cercle |
| `ui.disc(cx, cy, r, [level], [mode])` | `true` o `nil, error` | El cercle **ple** |
| `ui.text(x, y, text, [scale], [level], [mode])` | `true` o `nil, error` | Un text amb la cara del canvas i, si no en té, amb la font del sistema, `scale` vegades la seva mida (1 a 16) |
| `ui.text_width(text, [scale])` | píxels | Quant fa de llarg el text amb la cara del sistema: el que centra un text en una caixa d'amplada fixa |
| `ui.wrap_height(text, amplada, [scale], [línies])` | píxels | **Quant fa d'alt un text quan trenca per l'últim espai que hi cap** en aquesta amplada (0.200.67), amb el mateix trencament que dibuixa un `label`. `línies` és el sostre del control, **zero —el valor per defecte— per al text sencer**. És el que una app pregunta abans de fer un control tan alt com les seves paraules: una cel·la de graella és tan alta com el nom que porta a dins |
| `ui.line_height([scale])` | píxels | **L'alçada d'una línia** amb la cara del sistema (0.121.0). `ui.text` posa **el cim** de la línia a `y`, o sigui que un text centrat en una caixa és `y + (alçada − ui.line_height(scale)) / 2`. És l'altra meitat de `ui.text_width` i **no se suposa**, perquè les dues cares del sistema no fan la mateixa línia: la d'outlines del disc en fa onze píxels de línia per pas i la taula de cinc per set del flash en fa set (docs/92) |
| `ui.image(x, y, path, [w], [h], [mode], [mask])` | `true` o `nil, error` | **Una imatge d'un fitxer**: sense `w` ni `h` es dibuixa a la mida del fitxer; amb una mida, s'escala al més proper. **`mask`** (0.169.0, el setè) deixa els píxels que el PNG diu transparents tal com eren a sota en lloc de pintar-hi el blanc de l'alfa |
| `ui.image_info(path)` | `{format, width, height}` o `nil, error` | El que diu la capçalera del fitxer, **sense dibuixar-lo** |
| `ui.load_font(path)` | `font` o `nil, error` | **Una cara d'un fitxer**: del seu `res/` (`/res/x.lfont`, `.bdf`, `.pcf` o `.ttf`) o de la carpeta de cares del disc (`/fonts/dejavusans.ttf`, vegeu més avall, docs/70); el bloc de glifs és de l'app i compta al seu pressupost, i un `.ttf` és el fitxer sencer |
| `ui.font(font)` · `cv:font(font)` | `true` o `nil, error` | La cara de la vista i la d'un canvas; `nil` torna a la del sistema |
| `font:text_width(text, [scale])` | píxels | Quant fa de llarg una línia amb aquesta cara |
| `font:size()` | ample, alt, glifs | El que la cara diu de si mateixa |
| `font:release()` | `true` | Torna el bloc; el canvas que la feia servir torna a la del sistema |

- **`ui.idle()` és la pregunta del pintat, i el número surt de comptar des d'abans.** `ui.present` no
  espera el vidre: **torna de seguida** i la tinta continua pel seu compte, i `ui.idle()` és el que diu
  quan ha acabat. Per mesurar quant triga una pàgina es compta **des d'abans del `present`** fins que
  `idle()` diu que sí, i **no s'hi posa cap dormida pel mig**: una app que dorm 120 ms i després pregunta
  treu un 120 ms que és seu i no de la tinta (és el que va passar amb una pàgina sencera fins a la 0.19.2, i
  està escrit a `docs/95`, E-7). El motor del controlador no es marca ocupat en el mateix instant que rep
  la comanda, i per això el sistema no respon «ha acabat» fins passats uns mil·lisegons: és una guarda
  del conductor i no una mesura (`docs/50`).
- **Les imatges són fitxers i no taules de píxels a la memòria.** `ui.image` llegeix la capçalera, baixa les
  files una a una i les deixa al canvas, i el que queda al heap quan torna és el que hi havia abans. Els
  formats que es llegeixen avui són **PNG** (tipus de color 0, 2, 3, 4 i 6, profunditats 1 a 16, tots els
  filtres, **i les files en tants `IDAT` com vulgui el programa que el va escriure**: 0.189.55 —un de cada
  65 536 bytes de stream és el que fa un editor de dibuix, i fins llavors el lector refusava qualsevol imatge de més
  d'un, que és el que era `the file is not a picture this system reads` sobre una foto bona; els cossos es copien al
  bloc del cridador quan són més d'un, perquè el zlib d'aquest projecte és d'una sola crida—), **JPEG** (base i seqüencial estès, amb qualsevol factor de mostreig i marcadors de reinici),
  **BMP** (1, 4, 8, 16, 24 i 32 bits, amb paleta o sense, de dalt o de baix), **GIF** (87a i 89a, la primera
  imatge, LZW, transparència i entrellaçat —**i només la primera**: una pàgina d'e-ink mostra una imatge i no
  una animació, i el descodificador passa la resta del fitxer sense llegir-la; una animació al vidre és **una
  seqüència de PNG i un bucle**, que és el que fa l'app `loading` amb `tools/gif_to_frames.py`, 0.189.59—), **ICO** (una imatge de BMP o un PNG a dins) i la família
  **netpbm** (`PBM`, `PGM` i `PPM`, en text i en cru). I **`ICS1`**, la mena de fitxer d'un cau d'aquest sistema
  (quatre bits per píxel, l'amplada sempre parell): el cau d'un llibre que escriu `epub.thumbnail` es llegeix
  aquí com qualsevol altra foto, que és el que fa que una app deixi una miniatura i una altra la pugui pintar
  (0.146.0). El que no es llegeix es diu amb un codi i no es dibuixa
  malament: un PNG entrellaçat (Adam7), un JPEG progressiu o aritmètic, un JPEG de quatre components (CMYK) i
  un BMP comprimit amb RLE són `E_UNSUPPORTED`; un fitxer que diu ser una imatge i no ho és, `E_IO`; un de més
  gran de dos megabytes o una imatge de més de 4 096 píxels per costat, `E_INVAL`/`E_NOSPC`.
- **El color és el del paper.** Una imatge de color es converteix a les setze tintes del vidre amb la
  **luminància** (0,299·R + 0,587·G + 0,114·B, en aritmètica entera) i un **dither ordenat** de 4×4: un
  gradient de vuit bits es veu com un gradient i no com setze franges, i un negre pur és negre a tot arreu. Una
  imatge amb transparència es compon **sobre el paper blanc**, que és el que hi ha sota seu (docs/50).
- **La mida que es demana és un escalat al més proper.** `ui.image(x, y, path, w, h)` dibuixa la imatge a
  `w`×`h`; una imatge de 96×72 a 480×360 ocupa el doble de píxels de la pàgina i no s'interpola, perquè setze
  nivells no tenen res a interpol·lar (docs/30).
- **Cada dibuix guarda la seva regió i, si l'app la nomena, la seva qualitat.** `ui.rect(0, 40, 60, 120, 7,
  'gc16')` apunta «del (0,40) al (60,160), i que quedi bé»; `ui.rect(0, 220, 40, 40, 0, 'du')` apunta «aquest
  quadre, i ràpid». **Una qualitat nomenada és de l'app i el sistema no la hi discuteix**; el que no en porta
  és d'un control que es dibuixa demanant `du`, que és el barat i no una promesa sobre el panell (0.179.5).
  `ui.present()` dona a les regions que no en porten la qualitat de la pàgina, i com que el controlador només
  pot pintar una cosa alhora, la segona espera que la primera acabi (docs/50).
- **El que es pot ajuntar s'ajunta.** Dues regions de la mateixa qualitat que es toquen (a dos píxels)
  es pinten d'un sol cop, i dues tirades de text en són una. Si una app dibuixa més de vuit regions
  diferents abans d'un `present`, totes es tornen una de sola, amb la qualitat més forta de les que hi
  havia, i aquesta regió inclou la darrera que s'ha dibuixat; `ui.damage()` ho diu abans de pagar-ho.
  **Abans era un `gc16`** (0.179.5): una pàgina de nou controls es convertia en el pintat que fa el flaix
  sense que ningú l'hagués demanat, i ara qui decideix és el `present` com a la resta de pàgines (docs/50).
- **Una pàgina és un sol pintat** (0.179.5): si el que ha canviat cobreix **mig vidre o més**, o són **quatre
  caixes o més**, es pinta d'un cop —el panell pinta una caixa cada vegada i cada passada espera la tinta, o
  sigui que quatre caixes són quatre passades per una pàgina—. Dues caixes són dues: el cercle que marxa d'un
  control i el que arriba a un altre no es toquen, i ajuntar-les pintaria l'aire del mig.
- **I el que s'ajunta no pot pintar l'aire del mig** (0.177.4). La unió de dues regions que no es toquen
  és un rectangle que també cobreix el que ningú no ha canviat, i això és tinta al lloc equivocat en un
  panell que fa un flaix quan s'hi escriu. Una cel·la de la primera fila d'una graella i la de la fila de
  sota es pintaven com **una sola regió de 500×246** —les dues files— per dues cel·les de 250×123; ara el
  que s'ajunta pot afegir una quarta part de la peça petita i prou, o sigui que les lletres d'una paraula
  segueixen essent un pintat i les bandes no.
- **Una peça que el mapa ja deu no s'hi torna a posar** (0.177.4): si el que s'apunta ja és dins d'una
  regió pendent, la regió queda amb la qualitat més forta de les dues i no s'hi afegeix res. És el que
  feia que el dibuix d'una icona es pintés **després** de la cel·la que ja el tenia.
- **La vista no és el vidre.** Un canvas té una mida i **un lloc** (`ui.caps().x`/`.y`), i tots dos són
  del sistema: el dia que dues apps comparteixin el vidre, o que el sistema es quedi una franja, la
  vista d'una app serà més petita i estarà en un altre lloc. El dibuix i el `present` no ho noten —les
  coordenades són sempre de la vista— i és el sistema qui les tradueix al vidre, tallant el que queda
  fora (docs/50).
- **I la fila que decideix si un dit és de la barra és la del vidre, no la de la vista** (0.192.32): `turn_frame` preguntava a  `ui::canvas().y` —l'offset de la vista de l'app— quines files eren de la barra, o sigui que una vista que deia que començava a la
  fila zero (el vidre sencer d'una app) feia que **cada dit de les primeres 48 files fos de la pàgina**: el registre deia
  `the contact at 286,6 is the page's` i el gest que arribava no duia `on the bar`, i les dues targetes del sistema penjaven d'una
  barra que ningú no podia tocar. Ara es pregunta `bar::visible()` i `bar::height()`, i el mateix val a la franja de baix
  (`display::height() - bar::strip_rows()`), i la línia del contacte diu amb què ha comptat: `the contact at 286,6 is the page's
  (page turn 0, bar 1 of 48 rows, view at 48)`.
- **I les dues targetes es pregunten pel número del vidre, no per una conclusió** (0.192.33): `take_a_drag_down_from_the_system_rows` i
  `take_a_drag_up_from_the_system_rows` obren la targeta de dalt o la de baix quan el dit va caure a les primeres `bar::height()` files
  del vidre o a les últimes `bar::strip_rows()`, **llegint `Gesture::glass_y`** —el punt de la pàgina sencera abans de treure-hi l'offset
  de la vista— i no les banderes `on_the_bar`/`on_the_strip`, que són el que el gir del marc va concloure. La diferència és el que va
  deixar la placa sense panells tota una nit: el tàctil del GT911 deia que el seu vidre feia `0x0` després d'un son —la configuració no
  era al registre quan la va demanar—, el gir refusava cada dit i **cada contacte de les primeres 48 files era de la pàgina**. Amb
  això, ni una vista que digui que comença a la fila zero ni un xip que no sàpiga la seva mida poden deixar les barres del sistema
  sense dits. I una app amb el vidre sencer —que és legítim, ho ha demanat (docs/46 D1)— té el mateix gest: tornar la barra i obrir la
  targeta; un toc i un arròs de costat de les mateixes files segueixen essent de l'app.
- **I el vidre sencer és de l'app que el va demanar, i marxa amb ella** (0.192.30): the view can only be taken by a page, and a
  turn that finds the glass taken while **another** page is in front gives it back —`ui::give_back_a_stray_glass`, beside the
  three taps— and says the two names in the log (`the glass was taken by 'reader' and 'home_eink' is in front: the bar comes
  back`). Between that and the three taps, a board can no longer be left with the bar away: with `ui::canvas().y` at zero every
  finger on the top rows is the page's, and the two cards of the system hang from the bar —so the panels were dead and the glass
  still showed the old ink of a bar that was not there any more—. A `make_view(false)` that says no for want of memory is left
  **owed** and asked again on the next turn (docs/30, docs/50).
- **La vista és de l'app i no del vidre.** `ui.clear`, `ui.rect` i `ui.pixel` escriuen en un canvas que
  el sistema fa quan l'app arrenca (**240 840 B al Paper**, 4 bits per píxel: 540 × 892, que és la pàgina
  de 540 × 960 menys les 48 files de la barra i les 20 de la franja de baix); res no arriba a la pantalla fins a `ui.present`. Una app que dibuixa una cantonada deixa la pàgina anterior al voltant, i una que vol
  la pàgina sencera comença amb `ui.clear(15)`.
- **I les vint files de baix són del sistema també quan la barra encara no hi és** (0.192.28): tornar del vidre
  sencer fa la vista **abans** que la barra es torni a veure, i la pàgina es quedava les vint files de la franja
  (912 en comptes de 892) amb la franja pintada a sobre —i, de passada, el dit que hi cau no era mai «de baix», o
  sigui que la targeta de baix no s'obria—. El que es pregunta és `bar::strip_rows()`, que és el que la barra
  ocuparà, i no `bar::bottom_height()`, que és el que ocupa ara. Ho va trobar la suite del tàctil (docs/30, docs/46).
- **Els nivells són 0 (negre) a 15 (blanc)**, que és el que tenen els quatre bits del panell (docs/50).
- **Els modes són els del propi xip**, i una app tria el preu: `du` (text i menús), `du4`, `gc16`
  (imatges de qualitat i netejar el fantasma), `gl16`, `glr16`, `gld16`, `a2` i `init` (la primera, la
  de dos segons). Per defecte, `du`. Un nom que no és a la taula es **refusa**; no s'arrodoneix a un
  altre. **Els temps del full de dades no són el que fa la placa**: mesurat l'1/11 (docs/95, E-7),
  `gc16` pinta i neteja (450 ms), `du` pinta però deixa rastre (120 ms), i **`du4` i `a2` no van pintar
  res** —`present` deia `true` i el vidre no canviava—. Fins que això no estigui resolt, pintar amb `du` i
  **esborrar amb `gc16` sobre la mateixa regió** és el que deixa el blanc net.
- **Una cara pot venir de quatre formats, i el fitxer mateix diu de quin.** `ui.load_font` mira la primera
  línia: `lunok-font 1` és el format propi —una línia de directives i els glifs en `#` i `.`— i
  `STARTFONT` és un **BDF**, el mapa de bits que llegia un servidor X: `FONTBOUNDINGBOX` amb la caixa, i
  per a cada `STARTCHAR` el seu `ENCODING` i les files del `BITMAP` en hexadecimal, amb el píxel de
  l'esquerra al bit de més pes. El tercer és un **PCF**, que és un BDF compilat: comença per quatre bytes
  que no són text (`01 66 63 70`), porta les taules indexades —mètriques, bitmaps i codificació— i els
  números de cada taula van en l'ordre de bytes que diu **aquella** taula (el directori, sempre petit). El
  que en surt és **el mateix bloc de sempre** —setze per setze, fins a 96 codis del 0x20 al 0x7F, en ordre— i
  per tant res del que dibuixa no canvia: la cara del fitxer es dibuixa al costat de la del sistema i surt
  del **mateix font** tant si ve d'un `.bdf` com d'un `.pcf` (el `.pcf` és el `.bdf` passat per `bdftopcf`, i
  la prova comprova que el bloc de les dues és idèntic byte a byte). Un fitxer que
  no comença per cap de les tres coses es refusa amb `E_INVAL` i el motiu (`not a font: neither a lunok
  font, a bdf nor a pcf`), i també un BDF o un PCF amb un glif de més de setze columnes
  (`a bdf glyph is up to sixteen columns wide`, `a pcf glyph is up to sixteen columns wide`). D'un PCF no es
  llegeix el que no se sap i no s'endevina: una codificació de dos bytes, una unitat d'escombrat més gran
  que un byte, o els bits al revés es refusen amb el seu motiu. Un **`.pcf.gz`** (el que tenen les
  distribucions de Linux) encara no s'obre: li falta el gzip, que és el mateix deflate amb una capçalera.
- **Els contorns d'un TrueType, llegits i dibuixats** (1/11, 0.41.0, `lib/ttf`). Un `.ttf` no és una taula de
  glifs sinó **un directori de taules**, i el que una pàgina necessita són set: `head` (la mida del cos i com
  són els offsets), `hhea` i `hmtx` (el pas de cada glif), `maxp` (quants glifs hi ha), `loca` i `glyf` (on
  comença cada contorn) i un `cmap` **de format 4**, que és el mapa de segments de l'ASCII. Un glif és una
  llista de contorns de punts: els que la corba travessa i els que la dobleguen, o sigui **quadràtiques**, que
  es tallen en sis trossos rectes —fins a **384 arestes** per glif, i un glif que en demani més es torna a
  tallar amb **quatre i després tres trossos per corba** abans de refusar-lo, perquè una cantonada es veu i una
  lletra que falta no és una lletra— i s'omplen per **regla de gir**: cada aresta que travessa el mig d'una fila
  diu cap a on va, i un píxel és tinta quan el compte a la seva esquerra no és zero —això és el que fa que el
  forat d'una lletra sigui un forat i no una segona taca—. El que no es llegeix es refusa amb el motiu:
  `OTTO` (contorns CFF, un altre format), un glif fet de peces (`kComposite`), un glif que no cap ni amb tres
  trossos per corba, i un codi que el mapa no porta (`kNoGlyph`). **I arriba a les apps**: `ui.load_font('/res/x.ttf')`
  el reconeix pels quatre primers bytes, i el que canvia respecte de les cares de bits és doble: **el bloc de
  la cara és el fitxer sencer** (comptat al pressupost de l'app, fins a 128 KB, i els 3 072 B del bloc de
  glifs no es gasten) i **`scale` vol dir la mida del cos en vuitens de píxel** (`kOutlineBody` = 8), o sigui que
  `text(x, y, s, 3)` és una línia de 24 píxels de cos. `font:text_width` suma els passos de cada glif en lloc
  de multiplicar una cel·la, `font:size()` diu `0, 8, 0` (l'amplada és de cada glif i el nombre de glifs és
  del fitxer). El lector de contorns llegeix el mateix que els de bits: un `.ttf` amb les mateixes sis lletres
  que la cara de prova dona els mateixos traços a dues, quatre i sis mides. Les cares de debò són al disc
  (`/fonts`): DejaVu Sans, Serif i Sans Mono, retallades a l'ASCII imprimible amb
  `pyftsubset --unicodes=U+0020-007E` (8 084 a 10 896 B cada una), amb la llicència al costat
  (`/fonts/LICENCE.txt`). Són tres perquè **tres és el que el sistema guarda alhora**, i la quarta —la
  negreta— hi entra quan l'app torna una de les altres: `release()` és el que fa lloc.
- **Quan el sistema canvia la mida de la vista** —una rotació del vidre, un dia, o la banda del teclat que hi
  entra i en surt (0.84.0)— l'app rep `on_resize(width, height)`. El sistema no sap què hi va: la feina de tornar a
  dibuixar és de l'app, i `cv:resize(w, h)` és el que necessita un `panel` per prendre la mida nova. Una app sense
  `on_resize` és una app legal; simplement no dibuixa mai la vista nova.
- **I amb la banda a sobre l'app està en pausa** (1.1.37, l'amo: *«Quan el teclat o un panell desplegable del sistema
  estàn funcionant, l'app està en PAUSA»*, i en fer-ho: *«pausa dura, només s'actualitza la caixa de text»*): el nucli **no
  fa córrer el corxut de l'app** mentre el teclat és al vidre, igual que fa amb la targeta del sistema, o sigui que una
  pàgina que anima deixa de gastar la placa sota una persona que escriu. **El que continua passant** és el que és del
  nucli i no de la pàgina: les tecles escriuen a la caixa i la caixa **es repinta ella sola**, el bloc del cursor parpelleja,
  `on_change` i els altres ganxos dels controls es criden amb la coroutine suspesa (o sigui que una app pot encara tancar
  la banda des de `on_change` amb `kb:hide()`), i `on_resize` arriba quan la banda entra o surt. **El que no passa** és un
  torn lliure de l'app: un bucle que espera es queda on és fins que la banda marxa, i el camí de sort que no necessita la
  pàgina és el dit fora de la banda, que la tanca (docs/30, docs/90).
- **Quan el sistema torna una vista enrere** (0.163.0), l'app rep `on_back(depth)` amb **les vistes que li
  queden**: el pessic de gran a petit que ve de dalt de tot es del sistema, i el que fa és baixar una de
  les que l'app va apuntar amb `app.view_push()` i cridar aquest ganxo perquè la pàgina de sota torni al
  vidre. `depth = 0` vol dir que el pessic ha estat l'última pàgina que quedava, i **el ganxo no ha de
  tornar a baixar res**: el número ja l'ha baixat el sistema. Un `on_back` que cridi `app.view_pop()` deixa
  el comptador una vista per sota del que hi ha al vidre (docs/30).
```lua
local view = ui.caps()
ui.clear(15)                              -- la pàgina; el sistema ja l'ha deixada blanca al començar
ui.rect(0, 200, view.width, 40, 0, 'du')  -- un avís que es mou sovint, i ràpid: la qualitat és de l'app
ui.present()                              -- el que no en porta, la que demana la tinta de la pàgina
while not ui.idle() do sys.delay(100):await() end

function on_resize(width, height)
  -- la vista és una altra: torna a dibuixar-hi el que hi hagués
end
```

- **El text i les cares.** `ui.text` i `cv:text` dibuixen amb **la cara del canvas** i, si no en té cap,
  amb la font del sistema (5 × 7, **les dues caixes de lletres, 455 bytes de taula** a `lib/kernel/font.cpp`).
  Fins a 0.82.2 aquesta cara tenia només majúscules i plegava la minúscula a la seva capital; des de 0.83.0
  porta els dos alfabets (els codis `' '` a `'z'`), i per això una lletra escrita amb minúscula es veu
  minúscula a la caixa, a l'etiqueta i a l'editor. Una app pot carregar-ne d'altres amb `ui.load_font` des de
  `/res/fonts`, que són fitxers de text (vegeu la secció de les cares, més avall).
- Una app que dibuixa a la seva vista i espera que el vidre acabi té el patró sencer aquí: `ui.clear`,
  `cv:text`, `cv:present` i `ui.wait`.

### Les cares: un tipus de lletra que és un fitxer de text

**Una cara és una taula de glifs i una manera de llegir-los**, i la font del sistema és una cara com qualsevol
altra. Una app carrega una altra cara d'un fitxer amb `ui.load_font` —del seu propi `res/` o de `/fonts`, la
carpeta de cares del disc— i el que hi ha dins és **text pla** en el cas d'un `.lfont`: un glif per bloc i `#`
per tinta. El format, els motius pels quals un fitxer es refusa i com es paga la memòria són a
[`85 · Emulador`](85-emulador.md), que és on viuen les eines de treball; el que aquesta taula fixa és la crida
i el contracte.

- **Les cares del disc són una sola còpia per a tothom** (3/11, 0.68.0). Una cara de debò fa deu a vint
  kilobytes, i fins avui una app que en volia una se la posava a `apps/<id>/res/`: el mateix DejaVu viatjava
  dins de dues apps i el disc el pagava dues vegades. `/fonts` és el `res/fonts/` del disc vist des de
  l'arrel (docs/70), i una app **la llegeix i no hi escriu**, com `/apps`.
- **I des de la 0.174.1 `/fonts` és una porta de tres llocs i no un àlies** (l'amo: *«/fonts ha de ser com /apps
  ha de juntar /littlefs/fonts i /sd/fonts. En cas de el que veu l'app també suma el seu /apps/<id>/fonts»*):
  el disc —`res/fonts/`, que és on `ui::boot` busca la cara del sistema—, la targeta —`fonts/`, i la carpeta
  es crea si no hi és— i, **quan és una app qui llegeix, el seu `apps/<id>/fonts/`**. L'ordre és la de l'app,
  la del disc i la de la targeta, i un nom que dos llocs tenen es presenta dues vegades amb l'asterisc de
  `/apps` a la còpia de la targeta (`*dejavusans.ttf`), o sigui que **cada nom és un camí que es pot llegir**.
  Una app que porta la seva pròpia còpia d'una cara **la veu ella i la resta de la placa no**, i el llistat
  del disc des del prompt no la inclou: la carpeta és de l'app que corre (docs/70).
  El que hi ha avui: `dejavusans.ttf` (9 948 B), `dejavusans-bold.ttf` (**9 416 B**), `dejavusansmono.ttf`
  (8 084 B), `dejavuserif.ttf` (10 896 B), `dejavusans-latin1.ttf` (21 360 B), `dejavuserif-latin1.ttf`
  (23 856 B) i **`dejavusans-bold-latin1.ttf`** (20 312 B, 0.189.170) —les quatre primeres retallades a l'ASCII
  imprimible amb `pyftsubset`, i les tres `-latin1` amb `tools/ttf_latin1.py`, les dues del serif i del sans amb
  `--set latin1` (per als llibres i per a un número que porta el grau) i la del sistema amb `--set signs`
  (més avall)—, **una de cada format de bits que el nucli llegeix** —`sample-8x8.bdf` (862 B),
  `sample-8x8.pcf` (968 B) i `dejavusansmono-6x12.lfont` (9 017 B, fet amb `tools/ttf_to_lfont.py` a cos de
  deu píxels)—, i la llicència de DejaVu al costat, `/fonts/LICENCE.txt`. El lector i l'editor les fan
  servir i no en guarden cap còpia, i **les tres de bits hi són perquè la placa ensenya els quatre lectors
  en una sola pàgina**: és el que fa l'app `fonts` (docs/40, docs/90).

  **I la lleixa és de cares i de res més** (0.189.32, l'amo: *«Treu els arxius que no son fonts reconegudes de la llista»*):
  `/fonts` és una carpeta on una persona deixa una llicència, un readme o una cara d'un format que aquest nucli no llegeix,
  i la fila d'aquell fitxer era una fila grisa que no es podia prémer i prenia el lloc d'una cara. Ara **no es llista**: les
  files són les cares, el subtítol compta les que s'han deixat fora i **el motiu s'escriu a la consola, una línia per
  fitxer** (`fonts: LICENCE.txt none 8 147 not a face`), que és on es respon la pregunta «la meva font no surt» (docs/30,
  docs/70). **I tot el text de la pàgina és més gran** (l'amo: *«Fes mes gran tot el text, sobretot el títol»*): el títol
  d'una fila —la mostra de la cara— a sis passes (66 px) i les tres frases de sota a tres (33 px), i a la pàgina del detall
  el nom a `kSpecHead` i les frases a `kSpecNote`, dues passes més amunt de les que tenien (docs/30, docs/92).

  **I la pàgina d'una cara diu el que és i torna a la prestatgeria per una porta amb la marca del sistema**
  (0.189.31): el nom a `kSpecHead` i les frases a `kSpecNote` —més grans que la resta de la pàgina—, les files de
  la mostra a les quatre mides de sempre, **un `ui.textbox_multiline` sense vores i de només lectura entre els detalls i
  la porta**, ple de cinc passatges de *The Time Machine* (H. G. Wells, 1895, domini públic) —a un paràgraf per línia i
  amb `wrap`, o sigui que la mida de la pàgina i no el fitxer decideix on acaba cada línia, i el dit el mou quan no hi
  cap—, i el botó de tornar **a baix de tot, amb `icon = 'back'` a l'esquerra i la paraula a la dreta**
  (`icon_side = 'left'`), que és el dibuix de `res/icons/back.png` i no un d'aquesta app. El requadre dels passatges rep
  amb un **`weight`** el que els detalls i el botó deixen, o sigui que la pàgina d'una cara de quatre línies i la d'una de
  nou fan el mateix dibuix (docs/90).

  **I TRES COSES MÉS, PERQUÈ LA PÀGINA ES PUGUI MIRAR** (0.189.33, l'amo: *«El botó "back" de la vista detalls es molt
  lleig, l'icona es horrible, busca'n una de millor. Fes el botó mes petit i discret, que no ocupi tot l'ample, alineat a
  l'esquerra. Revisa el TextBox Multiline, no sembla que sigui el tipus de lletra de dalt, fes el tipus de lletra mes gran.
  Afegeix una progressbar al centre de la pantalla mentre hi sigui l'splash. Aquesta barra només l'has de mostrar quan l'app
  arrenca (abans de dibuixar res)»*):
  - **la porta és petita i va a l'esquerra**: `kDoorW` per `kDoorH` (200 × 72) i la paraula `Back`. Un botó de l'ample de la
    columna era una porta tan ampla com la pàgina, i la marca —un quadrat de l'alçada del botó— era una imatge de 64 px
    ampliada a 108, que en aquest vidre és una taca d'esglaons. Dins d'una **fila** de flux horitzontal el fill conserva
    l'ample amb què es va fer (un panell vertical els estira tots a l'ample de la columna), i la fila, que sí que és de
    l'ample de la columna, el deixa a l'esquerra (docs/30, docs/90);
  - **la marca de tornar és un xevró sòlid i no una fletxa de traços** (`tools/iconart.py`, el glif `angle-left` de Font
    Awesome en lloc de `arrow-left`): una diagonal prima és el primer que aquest panell converteix en escala, i el xevró es
    llegeix a quaranta píxels i a cent seixanta (docs/45, docs/92);
  - **els passatges es dibuixen amb la cara de l'exemplar** (`cv:font`, el mateix camp que un `ui.label`) i a `kSpecNote`
    en lloc de `kBody`: una pàgina d'una cara on la prosa de sota és una altra cara és una pàgina que menteix, i el cos puja
    un pas. Les files del requadre es parteixen amb la mesura d'aquella cara i no amb la del sistema (docs/30, docs/90);
  - **i una barra de progrés al mig del vidre mentre dura l'arrencada**: la pàgina ha de preguntar al nucli per **cada
    fitxer de la porta** abans de dibuixar cap fila —cada un és una cara oberta i tornada, el que aquesta app fa més
    lentament— i mentre dura hi ha al vidre la targeta de l'app, que el nucli va pintar abans que el guió existís. La barra
    hi cap **sense esborrar-la**: la pàgina de l'app és blanca i no ha pintat res, o sigui que el control danya la seva
    caixa i el `ui.present()` pinta aquella caixa i prou (un mode amb nom és la pàgina sencera, i la pàgina sencera és la
    targeta que se'n va). Es fa **una vegada**, abans de `build_shelf`, i es deixa anar abans del prestatge: una pàgina que
    es torna a construir no la torna a ensenyar, i la barra camina **vuit vegades com a molt** perquè una barra que costa
    el que costa el que informa és una pàgina que s'ha fet més lenta per dir que treballava (docs/30, docs/50).

  **I TRES COSES QUE ES VAN PREGUNTAR DE LA PÀGINA** (0.189.35):
  - **la fila dels accents diu què és** (l'amo: *«On posa "l'hora i el rellotge" de l'app Fonts, a la vista detall de la
    font, que significa? es una especie de placeholder?»*): no era cap rellotge ni cap farciment —era una frase catalana
    triada perquè porta accents **dins de paraules** (`l'hora`, `rellotge`), en una pàgina que és en anglès i que per tant
    no podia dir-ho—. Ara la fila és **els codis accentuats del joc Latin-1 i una frase que diu què són** (`À É Í Ó Ú à è ì
    ò ù Ç ç · the accented letters of a page`), escrita amb `string.char` com la resta de la fila i mesurada amb la cara
    (`fit_face`) com les quatre de sobre, i la nota de sota continua dient la meitat que falta (`the codes a face has not
    are blank`) (docs/30);
  - **el bloc d'una mostra que no hi cap es demana a una fila que no es veu** (l'amo: *«has posat un límit al número de
    sessions? I el tamany? també està limitat?»*): la resposta curta era que el número era el de la taula del nucli —vuit
    blocs— i la mida la d'aquesta app (16 512 B); la que va arribar amb la **0.189.36** és que **la taula ja no hi és** i el
    número és el que doni la memòria (docs/75). El que l'app pot triar és quin bloc es queda, i el tria: quan `sys.session`
    diu que no, **torna el bloc d'una fila que no és a la pàgina** amb `sys.session_destroy` i **torna a demanar una
    vegada** (`fonts: the block of <nom> is given back for this page`) —una pàgina que allibera setze kilobytes d'una fila
    que no es veu és una petició que sí que hi cap—. El dibuix és al llenç de la fila i no al bloc, o sigui que el que es
    perd és només que el pròxim arrencament el torni a dibuixar (docs/75);
  - **i el swipe de costat és la porta de tornar, cap a on sigui** (l'amo: *«A la vista detall registra el swipe a
    l'esquerra per fer "back"»* i, a la 0.189.37, *«com el faig cap a la dreta?»*): el sistema no té cap gest de nom
    `swipe` —un dit que llisca és un `drag` amb un `dx` i un `dy` (docs/30)— i el que torna és el `drag` que ha caminat de
    costat **`kBackSlop` (64) píxels o més**, a l'esquerra o a la dreta, amb més camí de costat que de dalt a baix (el signe
    només queda al registre: `fonts: back by the swipe, 240 px` és un dit cap a la dreta). Pren el mateix camí que el botó
    (`go_back`: la vista se'n va i el cercle es queda a la fila que s'havia obert), i fora d'un exemplar el `drag` del
    prestatge es llença com abans, que allà no hi ha enlloc on tornar. Un `drag` que va sobretot cap amunt o avall segueix
    essent el requadre dels passatges que llisca.

  **I LA PORTA DE TORNAR JA NO HI ÉS** (0.3.17, l'amo: *«Treu el botó UI "back" de la vista detall de Fonts»*): el botó de
  `icon = 'back'` i el que el feia servir (`door_row`, `kDoorW`, `kDoorH`) s'han tret i **el requadre dels passatges baixa
  fins a l'última fila del vidre**, que és el que la pàgina volia dir des de la 0.189.33. Les tres maneres de sortir són les
  de qualsevol altra pàgina d'aquesta casa: la fletxa de la targeta del sistema, un dit que camina de costat més de
  `kBackSlop` píxels i el pessic. Res del camí no s'ha mogut: `go_back` és el que fan el swipe i l'`on_back` de la targeta,
  i el registre del swipe segueix dient el camí (`fonts: back by the swipe, 240 px`).

  **I LA BARRA DE L'INICI CREIX SOBRE L'SPLASH I LA PÀGINA ARRIBA SENCERA AL FINAL** (0.189.38, l'amo: *«l'intenció es
  mostrar una barra de progrés sobre l'splash de Fonts: Fes que al arrencar l'app no refresqui la seva vista (no comunicant
  damage al panell?) a la pantalla eink, així es queda l'splash amb la barra de progrés que creix mentre l'app carrega
  completament … Un cop acabat, amaguem la barra de progrés i refresquem la vista sencera»*): el `res/splash.png` del
  manifest es pinta al vidre abans que el guió existeixi i el sistema **deu la pàgina sencera** —aquest deute és el que fa
  fora la imatge—, o sigui que el `ui.present()` de la barra pagava el deute i pintava la pàgina blanca de l'app **al primer
  pas**. Ara la barra i les seves vuit passes fan `ui.present_over()`: el vidre rep **només la caixa de la barra**, damunt de
  la imatge, i el deute es queda per al `ui.present()` que `build_shelf` ja fa un cop la barra s'ha deixat anar, que és la
  pàgina de l'app sencera i neta (docs/30, docs/50).

  **I LA BARRA ÉS UNA LÍNIA I PROU** (0.189.40 i 0.189.41, l'amo: *«Fes la barra mes fina, pósala mes avall, sota del
  "loading" i assota, vull que posis un label amb el nom del tipus de lletra que s'està carregant»* i, quan el va veure,
  *«Baixa una mica mes la progressbar i fes-la mes fina (menys alta) el text queda horrible. Treu-lo. Amb la barra serà
  suficient»*): el `res/splash.png` mesurat al vidre té l'emoji del títol fins a la fila **433**, la ratlla a **501**,
  «Fonts» a **529..560**, «loading...» a **594..609** i la marca «lunokOS» des de **669**. La barra era del gruix del cos de
  la lletra i estava **al mig de la pàgina, damunt de la paraula «Fonts»**; ara és **320 × 9** a la fila **636**, dins dels
  seixanta píxels lliures entre la frase i la marca, i **no hi ha cap nom a sota**: el `ui.label` de la família que es
  llegeix es va treure perquè una línia de text sota una línia de tinta no és una cosa que es vulgui mirar. **Nou píxels és el
  mínim**: el marc d'una barra d'aquest sistema fa un píxel i només es dibuixa per sobre de vuit, o sigui que vuit o menys és
  una pista sense vora i sobre el paper una taca. **El lloc va en files del vidre i no de la vista** —la vista comença
  quaranta-vuit files més avall— i el nom de la família no es perd: surt **al registre**, `fonts: loading <família>`, una
  línia per passa de la barra (vuit i no disset) (docs/30, docs/50, docs/85).

  **I una llibreria de vuit cares més, totes sota l'OFL** (11/11, 0.178.4): `literata-latin1.ttf`
  (31 120 B), `merriweather-latin1.ttf` (28 728 B), `atkinsonhyperlegible-latin1.ttf` (22 328 B),
  `opendyslexic-latin1.ttf` (20 660 B), `bitter-latin1.ttf` (26 000 B), `sourceserif-latin1.ttf`
  (33 600 B), `inter-latin1.ttf` (24 056 B) i `ibmplexsans-latin1.ttf` (22 444 B) — dues serif de
  llibre, dues de pantalla, una de lectura fàcil i una pensada per a la dislèxia—, **208 936 B les vuit** i
  les seves llicències a `/fonts/OFL.txt` (8 147 B, que són 217 083 amb les cares). Cada fitxer és un **subset** de la família original: el
  sistema llegeix una cara d'un fitxer de com a molt 128 KB (`kFontFileBytes`, més avall) i les originals
  van de 328 KB a 4,6 MB, o sigui que totes vuit són **Versions Modificades** de l'OFL i ho diuen al
  fitxer de llicència: retallades al joc de codis de les cares `-latin1` (`--set latin1`), les famílies
  variables fixades a la instància Regular (pes 400), i **3 de les 8 renombrades dins del fitxer** perquè
  la seva línia de copyright reserva el nom —Merriweather és `Lunok Serif`, IBM Plex Sans és `Lunok Sans`
  i OpenDyslexic és `Lunok Readable`—, que és el que demana la secció 3 de la llicència. El nom del
  fitxer sí que diu la família, que és el que una persona busca al llistat de `/fonts`.
  **OpenDyslexic és, a més, una conversió**: només es publica en CFF i aquest nucli refusa el CFF per nom
  (`a font of CFF outlines is not read`, `lib/ttf`), o sigui que els seus contorns s'han passat a TrueType
  abans de retallar-los (docs/85).

- **La cara del sistema porta també els signes d'una tecla** (8/11, 0.158.0). `dejavusans-bold.ttf` era
  l'ASCII imprimible i prou, i un signe com `÷`, `×` o `±` **no hi era**: el byte s'escrivia, la línia
  avançava i el vidre quedava buit. La cara es fa ara amb `python3 tools/ttf_latin1.py --ttf
  <DejaVuSans-Bold.ttf> --out data/res/fonts/dejavusans-bold.ttf --set signs`, i aquest joc és l'ASCII més
  nou codis: el `±` (`U+00B1`), el `×` (`U+00D7`), el `÷` (`U+00F7`), les quatre fletxes (`U+2190` a
  `U+2193`) i el retrocés (`U+232B`). Són **104 glifs**, **9 416 B** en comptes de 8 548 (868 B més de disc i
  de RAM mentre la cara del sistema és carregada), i el glif més gran de 78 punts i 5 contorns, dins del que
  el lector accepta (docs/75). Són exactament els signes que el projecte del paper coïa a les seves cares de
  mapa de bits (`tools/fontgen.py`, 216 codis amb les fletxes), i el motiu és el de sempre: la calculadora
  escriu el signe de la tecla i no el nom de l'operació (docs/92 §34). La prova que ho mesura és el cas de la
  calculadora de `test_apps`, que llegeix l'amplada dels quatre signes i una amplada de zero és un test
  vermell. El que no hi cap segueix sent un forat: la cara del sistema **no** porta les lletres amb accent,
  i una app que les vol carrega `/fonts/dejavusans-latin1.ttf` amb `ui.load_font`.

- **I el mateix passa amb el grau d'un termòmetre** (0.189.170, la `Meteo`): `°` és el codi **176** de Latin-1, la cara del
  sistema no el porta i el número s'acabava amb un forat. `dejavusans-bold-latin1.ttf` és la **mateixa família i el mateix
  pes** amb el joc Latin-1 a dins (201 codis, 20 312 B, `tools/ttf_latin1.py --set latin1` sobre `DejaVuSans-Bold.ttf`), i la
  pàgina la demana per a si mateixa amb `ui.font(ui.load_font('/fonts/dejavusans-bold-latin1.ttf'))`. **Els controls es
  queden la cara del sistema** —una etiqueta o un botó no dibuixen res que no sigui ASCII en aquest sistema— i la cara de la
  pàgina és la que fa servir el text que l'app pinta a mà (`ui.text`), que és on surt el grau. Una cara que no hi és no és cap
  error: `ui.load_font` torna `nil` i la pàgina funciona amb el forat de sempre (docs/30, docs/45).

- **Una cara que ha de viure amb les altres es posa a la línia del sistema** (11/11, 0.178.4):
  `tools/ttf_latin1.py` té `--fit-line`, que escala la tinta de la cara a la línia que el nucli li dona i
  posa la línia de base on la tinta diu. Un pas de `scale` és un cos de **nou** píxels (`kOutlineBody`) i
  una línia d'**onze** (`kOutlineLine`), i la línia de base es calcula amb l'`ascent` del fitxer: una
  família amb la tinta d'1,86 em —OpenDyslexic— s'escapa de la caixa de l'etiqueta on es dibuixa i les
  línies d'una pàgina es trepitgen. Les cares de DejaVu no el necessiten (la seva tinta és 1,207 em, que és
  la línia); les vuit de la llibreria sí, i amb l'opció queden totes amb **1,212 em** de tinta dins dels 11
  píxels de la línia, la qual cosa es comprova amb `--check` sobre cada fitxer.

- **Una cara d'outlines porta els codis que porta el fitxer, i el byte és el codi** (7/11, 0.127.0). Fins a
  0.127.0 el dibuix d'un text saltava qualsevol byte per sobre de `0x7F` abans de preguntar-li res a la
  cara —dues línies, una a l'amplada i una altra al dibuix—, i això volia dir que un `é` no es podia
  escriure ni amb un fitxer que el tingués a dins. Avui qui decideix és la cara: si el fitxer porta el
  codi, la lletra avança i es pinta; si no, és un forat i la línia avança igual. El text d'aquest sistema,
  doncs, **és d'un byte per caràcter** —Latin-1 quan la cara ho és—, i convertir UTF-8 a aquest byte és
  feina de qui llegeix el text i no de qui el dibuixa.
- **La cara del llibre, i els glifs fets de peces** (7/11, 0.127.0). `dejavuserif-latin1.ttf` surt de
  `python3 tools/ttf_latin1.py --ttf <DejaVuSerif.ttf> --out data/res/fonts/dejavuserif-latin1.ttf`: 232
  glifs —l'ASCII, les lletres de `U+00A0` a `U+00FF`, els guions llargs, les cometes, els punts suspensius
  i el bullet—, **23 856 B**, i el glif més gran de 85 punts i 5 contorns (el lector en vol 256 i 64,
  docs/75). L'`e` amb accent és el que fa falta explicar: el DejaVu l'escriu com **un glif fet de peces**
  (la `e` i l'accent, cada un amb el seu dibuix i un desplaçament) i `lib/ttf` refusa això per nom, o sigui
  que el fitxer només retallat donava l'amplada bona i **cap tinta**. L'eina camina les peces amb
  `DecomposingRecordingPen` i el que en surt és el dibuix; amb els **55** compostos aplanats, l'`é` es
  pinta. La prova que ho mesura és el cas `test_a_latin1_face_draws_the_accented_letters` de `test_font`.

- **Una cara pot ser parcial**: un codi que no hi és es dibuixa com un forat i la línia avança igual, o sigui
  que una cara de deu xifres és una cara legal i el text del voltant no es desplaça.
- **Els bytes de `0x80` a `0x9F` són els caràcters de Windows-1252** (0.156.0): aquesta franja no té cap
  imatge a Latin-1 i és on la 1252 posa les cometes, els guions llargs, els punts suspensius i el bullet, que és
  la convenció amb què escriu una pàgina de llibre. El tokenitzador (`lib/epub`) ja convertia `&#150;` en un sol
  byte `0x96`, i `lib/ttf` responia «no hi ha aquest glif» i el guió **desapareixia**; ara el byte es tradueix al
  caràcter que vol dir abans de buscar-lo al fitxer (`ttf::glyph_of`), o sigui que un llibre en CP1252 i una
  entitat numèrica dibuixen el mateix. El que la cara no porti segueix sent un forat.
- **Els cinc codis que la 1252 deixa buits són les fletxes i el retrocés** (8/11, 0.158.0). La franja
  `0x80`–`0x9F` té un forat a `0x81`, `0x8D`, `0x8F`, `0x90` i `0x9D`, i allà no hi pot haver mai cap caràcter
  d'un fitxer; el sistema els dona als signes que un text **no es pot escriure d'una altra manera**, perquè un
  text és d'un byte per caràcter i la fletxa del Unicode (`U+2190`) no hi cap: `0x81` és `←`, `0x8D` és `→`,
  `0x8F` és `↑`, `0x90` és `↓` i `0x9D` és `⌫`. **El projecte del paper no ho necessitava** perquè el seu text
  era UTF-8 i les seves cares s'indexaven per punt de codi (`OLD/PaperOS/src/gfx/text.cpp` decodifica la
  cadena abans de buscar el glif); aquí el byte és el codi i prou, i aquests cinc són l'únic lloc on una fletxa
  pot viure (la taula és a `lib/ttf/src/ttf.cpp`, docs/92 §34).
- **I els codis per sota de l'espai són el lloc de les marques** (9/11, 0.173.0). Un byte de `0x01` a `0x1F`
  no és cap dibuix —fins a 0.172.2 l'amplada i el dibuix d'una cara d'outlines el saltaven—, però tampoc no
  és res que un text de debò pugui voler dir, i quan el text és d'un byte per caràcter és l'única cambra que
  cap pàgina ni cap llibre no farà servir mai. **Una cara d'outlines que porti una figura en un d'aquests
  codis la dibuixa**; la que no la porti respon un forat, exactament com abans, i per això cap text existent
  canvia ni de mida ni de tinta. Les cinc marques del rellotge de fitxatge —el play, la pausa, el stop, l'ull
  que obre la setmana i la fletxa enrere— són els codis `1` a `5` de `apps/timeclock/res/keys.ttf`, que fa
  `tools/make_keys.py` amb els glifs de `FontAwesome.otf` (els mateixos de què sortia el `keys.pof` del
  projecte del paper), i les pinta **el títol del botó** amb `botó:font(cara)` —la cara que el botó fa servir per
  mesurar i per dibuixar el seu `title`—, que és el que fa la tecla d'aquell projecte amb el seu `set_text()`
  (docs/45).
- **Qui converteix la cara en píxels és el nucli, i ningú més.** La cadena sencera és
  `cv:text`/`ui.text` → `luabind` (`text_at`) → `ui::canvas_text` (`lib/kernel/src/ui.cpp`) → `draw_text` →
  `font::runs(face_of(canvas.face), …)`, que camina els glifs i deixa cada tros com un rectangle al buffer
  del canvas. **El mapa de bits d'un tipus de lletra no surt mai del nucli**: a Lua arriben un número de mà
  (`ui.load_font`), tres números que descriuen la cara (`font:size`) i una amplada (`font:text_width`). Una
  app no processa cap font, i si ho intentés no tindria amb què: l'objecte `font` no té cap camp de glifs ni
  cap crida que els torni.
- **I la tinta d'una línia de llibre també és del nucli** (7/11, 0.129.0): `font::Ink` porta la **negreta**
  (el mateix rectangle un píxel més a la dreta, que és el que fa una cara d'un sol pes), la **cursiva** (un
  biaix fila a fila, un cinquè de l'altura del glif) i el **salt** del `sup`/`sub` (un terç de línia amunt,
  un cinquè avall, sense fer créixer la línia). `ui::canvas_text_styled` és la crida que ho fa sobre un
  canvas, i **no té porta a Lua**: qui la necessita és el lector de llibres, que és del sistema, i una app
  no ha de poder demanar una negreta que la cara que ha carregat no té (docs/46, A4 i D5).
- **La memòria és de l'app**: el bloc de glifs (`96 × 16 × 2 = 3 072` bytes) compta al pressupost
  (docs/75) i torna quan l'app crida `font:release()` o quan l'app s'acaba; un canvas que la feia servir
  torna a la font del sistema en comptes de llegir un bloc que ja no hi és.
- **Per mirar-ho**: el lector carrega una cara del disc i la dibuixa al costat de la del sistema, i diu a la
  consola els números de cada cara (mida, amplada de la línia i bytes del bloc).

### `ui.canvas`: el canvas d'una app, que és un control

**Un canvas és un buffer amb un lloc dins del que el conté.** La vista de l'app és el canvas arrel (el que
fan servir `ui.clear`, `ui.rect` i `ui.pixel`), i `ui.canvas(w, h)` en fa un altre **a dins de la vista**.
Els canvas es guarden en un **arbre**: quan l'app fa `ui.present`, cada canvas es compon al seu lloc dins
del seu pare, i el pare dins del seu, fins que la vista és una sola imatge al vidre. L'ordre és el
d'aparició: **un canvas fet després queda al davant** del que ja hi era.

| Mètode | Torna | Notes |
|---|---|---|
| `cv:rect(x, y, w, h, [level], [mode])` | `true` o `nil, error` | Com `ui.rect`, però al canvas propi |
| `cv:pixel(x, y, [level], [mode])` | `true` o `nil, error` | Un píxel |
| `cv:invert(x, y, w, h, [mode])` | `true` o `nil, error` | Com `ui.invert`, però al canvas propi (0.178.0): és el que fa servir el llançador perquè la icona es giri amb la cel·la on és el dial |
| `cv:fill(x, y, level, [mode])` | `true` o `nil, error` | **El cubell** (0.192.47): la regió del to que hi ha a `x, y` es torna `level`, i el to que es llegeix és **el de la tinta del canvas** i no el que l'app creu que ha dibuixat —un traç gruixut deixa escletxes, i un cubell que llegís un model del dibuix les deixaria blanques—. És una primitiva del nucli (`canvas_flood`) i no un bucle de Lua: la pàgina d'un dibuix és de centenars de kilobytes de quatre bits i l'intèrpret els pagaria en torns. La pila de trossos és de la memòria extra i el que no hi cap deixa la regió a mitges pintada i prou (docs/30, docs/50) |
| `cv:capture(session, [offset])` | enter o `nil, error` | **Els píxels del canvas a la memòria de sessió** (0.179.0): quatre bits per píxel i l'amplada del canvas, o sigui el que `cv:blit` torna a pintar; torna quants bytes hi ha escrits i `E_NOMEM` si el bloc és més petit que el canvas. És com una app guarda una imatge que ja ha descodificat (docs/75). **I el bloc no sap quina amplada té**: el desa qui el fa, i l'amplada que es dona a `cv:blit` ha de ser **exactament la del canvas que es va capturar**. Un canvas té un nombre sencer de bytes per fila i `ui.canvas` **retalla una amplada senar** (315 demanats són 314), o sigui que una app que desa el 315 que va demanar escriu les files amb 157 bytes i les torna a llegir amb 158: la imatge surt **esbiaixada dos píxels per fila**, i la pàgina sembla unes ratlles diagonals i no una còpia (trobat a l'app `fonts`, 15/11). L'amplada d'una mostra es demana parell (`w + w % 2` quan encara cap a la caixa) i el cap del bloc i el `blit` diuen el mateix número |
| `cv:blit(session, offset, x, y, w, h, [mode])` | `true` o `nil, error` | **Un bloc de píxels al canvas** (0.179.0): una còpia i no una descodificació —ni fitxer ni escala—, que és el que fa que el llançador pinti la icona d'una cel·la sense llegir res del disc. És la mateixa primitiva que fa servir una pàgina de llibre per a les seves làmines (docs/46) |
| `cv:export(path[, code])` | enter o `nil, error` | **El canvas, escrit com una imatge d'un fitxer** (0.192.51, l'amo: *«Si exportar la imatge a png es massa feixuc per l'app lua, que ho faci el sistema (li passes el canvas i ell guarda)»*): l'app dona la **ruta** i el sistema hi escriu un **PNG de vuit bits de gris** amb els seus píxels; torna quants bytes té el fitxer, o `nil, ENOENT` si el camí no es pot resoldre i `nil, EIO` si l'escriptura falla. **L'app no passa ni un byte**: els píxels ja són dins el nucli i el que viatja és la ranura del canvas, o sigui que això no té el cost d'un `cv:capture` seguit d'un `files.write` —i és el que fa que l'`Export` del Paint deixi de penjar el torn, perquè abans eren cinc-centes quaranta files llegides des de Lua i tornades a escriure. El `code` és la llicència del fitxer, com a `files.write` (per defecte `EACCES`). El PNG és **gris de vuit bits** i no d'un bit: el paper del Paint és antialiàtic i un bit se'n queda només la vora; el zlib va **stored**, que és tan vàlid com qualsevol i més gran, perquè aquest projecte sap descomprimir i no comprimir (`png_bytes`, `lib/img`). El que es desa és **el canvas sencer i cru**, sense l'escala ni el retall que fa `ui.image` en llegir-lo: l'exportació és el dibuix i no la seva vista |
| `cv:clear([level], [mode])` | `true` o `nil, error` | Tot el canvas |
| `cv:place(x, y)` | `true` o `nil, error` | On seu dins del pare, en píxels del pare |
| `cv:resize(w, h)` | `true` o `nil, error` | **Una altra mida** per a un control que no té píxels propis (un panel, una etiqueta, una caixa de text): la mesura del grup; el que la necessita és un `on_resize` que torna a col·locar la pàgina (0.84.0). Un canvas **amb buffer** la refusa: els seus píxels són un bloc demanat amb una mida, i una altra mida és un altre canvas |
| `cv:rect`, `cv:frame`, `cv:line`, `cv:circle`, `cv:disc`, `cv:text` | `true` o `nil, error` | Les mateixes primitives que la vista, dibuixades al canvas propi |
| `cv:image(x, y, path[, w[, h[, mode[, mask]]]])` | `true` o `nil, error` | **Una imatge d'un fitxer, dins d'aquest canvas** (0.153.0), amb el mateix `mask` que `ui.image` (0.169.0): és el que fa servir el llançador per posar la icona d'una app dins la cel·la de la graella, i és `ui.image` amb el canvas propi com a destí i no la pàgina. El camí és el que una app pot llegir (docs/70), i `/apps/<id>/res/icon.png` ho és: un manifest és públic |
| `cv:add(fill)` | `true` o `nil, error` | El fill passa a estar **dins** d'aquest canvas, i és l'últim (la capa del davant). Un canvas té **un sol pare** |
| `cv:draw()` | `true` si ha dibuixat, `false` si no hi havia res | **Es dibuixa ell i després pregunta als fills**, en l'ordre en què es van afegir. **Si no té cap canvi, no fa res** |
| `cv:invalidate([x, y, w, h])` | `true` o `nil, error` | «Ha canviat el que ensenyo». Amb una caixa, **això** és el que s'ha de pintar; sense, tot el canvas |
| `ui.root()` | **l'objecte de la vista** | El mateix cada vegada: la vista també és un control, amb els seus `add`, `draw` i fills |
| `cv:parent()` | el pare, o `nil` | El canvas que el conté; `nil` vol dir que és la vista |
| `cv.on_draw` | el camp que posa l'app | `function(self)` que pinta el canvas propi; opcional. **A la vista** (`ui.root()`) és el que fa que el sistema li demani el forat que deixa una targeta en comptes d'omplir-lo de paper (0.173.3): el dibuix es crida **tallat en aquell requadre**, o sigui que ha de pintar el que li toca i no ha de fer res més quan un modal marxa (docs/30, docs/90) |
| `cv.children` | taula | Els fills, en l'ordre en què s'han afegit (la manté `cv:add`) |
| `cv:caps()` | `{width, height, x, y}` | La seva mida i el seu lloc |
| `cv:damage()` | número | Quantes regions seves esperen ser compostes |
| `cv:release()` | `true` | **Demana** que el control desaparegui: l'objecte queda mort de seguida, i el buffer es neteja i es torna **al final del proper `present`**, quan la pàgina ja ha estat tapada |

- **Un control és un canvas amb fills, i dibuixar-lo és preguntar-los.** `cv:draw()` crida el seu
  `on_draw(self)` i **després cada fill amb el seu `draw()`**, en l'ordre en què es van afegir: la vista
  d'un control es compon cridant els fills, i el que es va afegir després queda al davant. Un control
  sense `on_draw` és un control que només passa el torn. L'ordre dels fills és el de les capes, i el
  sistema composa amb el mateix ordre quan l'app fa `ui.present`.
- **Qui es redibuixa només pinta el que deu.** Mentre corre un `on_draw`, **totes les primitives d'aquell
  canvas es tallen a la caixa del canvi**: una app pot demanar el canvas sencer i el sistema li'n deixa
  pintar només el tros. I amb la qualitat que demana cada primitiva, que és la que viatja fins al vidre.
  Un control que pinta un dígit de rellotge que ha canviat paga la caixa del dígit, no la pàgina.
- **El senyal no puja sempre.** Un control que ha canviat el seu contingut **no fa repintar el pare**: la
  seva capa es compon a sobre del buffer del pare al `present`. Qui fa repintar el pare és el que deixa un
  forat: **moure** un control (el pare repinta exactament el rectangle que el fill ocupava) i **treure'l**
  (el pare repinta el lloc on era).
- **Un control que marxa es neteja abans de ser alliberat.** `cv:release()` **no allibera res**: marca el
  control (i els seus fills), diu al primer control que pinta **un sol rectangle —el del control que marxa**,
  no un per fill, perquè els dels fills són tots a dins del seu— i al final del `present` següent —quan
  aquella zona ja ha estat tapada— **esborra el buffer** (el deixa blanc) i torna el lloc. Així no queda cap
  resta fantasma ni al paper ni al buffer que rebrà un altre canvas. **El destructor no és a l'abast de
  Lua**: el que l'app crida és la petició, i l'alliberament el fa el sistema quan la pàgina és neta.
- **Un objecte que apunta a un control que ja no hi és no és un punter penjat.** L'objecte de Lua es guarda
  **l'espai i la generació**, i cada crida comprova els dos: si el control ha marxat, la crida respon
  `nil, E_INVAL` («aquest canvas ja no és a la pantalla»), `tostring` diu `canvas (gone)`, i el recolector
  no allibera res dues vegades. Un canvas nou pot ocupar aquell espai, però **no es pot escriure a través de
  l'objecte vell**, perquè la generació de l'espai ha avançat.
- **Un control amb res de nou no es dibuixa.** Cada canvas sap si té alguna cosa a refer: neix amb el
  senyal posat, el perd quan s'ha dibuixat, i el torna a tenir quan **es mou**, quan canvia de pare, quan
  se li assigna un `on_draw` nou o quan l'app crida `cv:invalidate()`. El senyal **puja als pares**,
  perquè un fill que s'ha mogut deixa els seus píxels dins del buffer del pare i és el pare qui els ha de
  tapar. `ui.present()` dibuixa el que ha canviat i prou: **`on_draw` no es crida si no hi ha res a
  fer**, i el segon `present` seguit d'un canvi qualsevol no pinta ni una regió.
- **Un sol pare.** `cv:add(fill)` treu el fill del canvas on era i el posa al final d'aquest; el seu
  `place(x, y)` passa a comptar-se en els píxels del pare nou. Un canvas no pot anar dins d'ell mateix
  ni dins d'un dels seus fills, i la vista de l'app no és filla de ningú.
- **Les primitives són les mateixes a la vista i a un canvas**, i cada una deixa **una sola regió de
  dany** —la caixa que ocupa— i no una per píxel: una línia diagonal no ha de semblar dos-cents dibuixos,
  o la llista de vuit s'omple i tot el canvas es pinta d'un sol cop (docs/50). Una línia recta
  horitzontal o vertical es pinta com un rectangle i és exacta; la resta és Bresenham. El cercle i el disc
  són l'algorisme del punt mitjà, sense coma flotant.
- **El color és el nivell**, de 0 (negre) a 15 (blanc), perquè és el que té el vidre: no hi ha color de
  debò en aquest panell i no se'n inventa cap (docs/50).
- **Un canvas té vora.** El que es dibuixa fora de la seva mida **no es pinta** —ni al canvas ni al pare,
  ni a la pàgina— i un rectangle més gran que el canvas queda tallat a la vora. És el mateix que fa un
  text amb la caixa on no pot entrar (`docs/50`).
- **Una imatge que es dibuixa a la seva pròpia mida es copia per files** (1.0.10): `cv:image(x, y, camí, 256, 256)` d'una imatge de
  256×256 no recorre els píxels un a un —el tros d'un mapa ja és el que el vidre pren i el bucle costava vint-i-cinc mil·lisegons—; la
  fila sencera va d'una tirada quan el dibuix cau en un píxel parell, i la resta de mides fan l'escalat de sempre (docs/75).
- **I una imatge pot començar fora del canvas** (1.0.10): `cv:image(-118, -47, camí, 256, 256)` pinta el tros que cau dins i
  deixa la resta a la vora, com qualsevol altra primitiva. Abans el pont de Lua refusava un `x` o un `y` negatiu amb `E_INVAL` i
  la imatge **no es pintava sencera**, o sigui que un mosaic de trossos iguals al mapa perdia tota la fila de dalt i tota la
  columna de l'esquerra (l'app `map`, docs/40). El sostre de 4096 píxels de costat hi continua sent.
- **El que costa és el que ha canviat.** Un canvas recorda què ha pintat des de l'última composició, i el
  pare només copia això: un canvas que no ha pintat res **no costa res**, i un text sobre una imatge no
  necessita cap transparència ni cap màscara (docs/90).
- **La qualitat viatja amb la tinta**: el `mode` amb què s'ha pintat una regió és el que s'usa quan la
  regió arriba al vidre, passi pels canvas que passi.
- **Un sol sostre**: els controls que hi caben són **els que la taula de la memòria extra
  permet** —milers, i el nombre el diu el log a l'arrencada (docs/75)—, i el de les vistes pròpies **ja no
  és un número del capçal** (0.174.5: eren **vuit** comptant la de l'app, i el llançador d'onze apps es
  quedava quatre caselles sense icona perquè la vuitena imatge responia `nil`). Un control sense vista no
  gasta ni un byte de píxel; si no hi ha lloc, `ui.canvas` o `ui.control` responen `nil` amb `E_NOMEM`, i
  el llançador **diu per què** una imatge no té caixa (`home: <id> has no picture: …`), perquè una graella
  de noms amb mitja dotzena d'icones que falten i cap línia sobre el que ha respost la memòria és una
  pàgina que amaga (docs/90).
- **Un control sense vista no és cap forat a l'arbre**: els seus fills es componen igual, amb el
  desplaçament de cada capa sumat, i el que ell dibuixa cau al canvas que el conté (el primer que en té) i
  **es talla al seu marc**: no pot pintar fora de la seva caixa. Un `UILabel` no necessita cap buffer.
- **Una vista feta de nou se'ls emporta**: si el sistema torna a fer la vista (una rotació, un `ui.resize`),
  els canvas de dins moren, i un objecte que l'app encara tingui **respon `nil, E_INVAL`** en lloc
  d'escriure al canvas que hagi ocupat el seu lloc.
- **Moure un canvas sí que torna a pintar el que deixa enrere**: el pare (o el primer control que pinta,
  si el pare no té buffer) rep exactament el rectangle que el fill ocupava, i el fill es compon al lloc nou.
- Dos canvas col·locats i compostos amb un sol `ui.present` és el que fa un editor de text amb el full i la
  barra de desplaçament a sobre: cada un té el seu buffer i el pare els compon.

### `ui.map`: el mapa, un control del sistema (1.1.30)

**Un mapa és un control i no una pàgina que dibuixa** (l'amo: *«Converteix el mapa en un control UI, i l'app Map l'utilitza. Així el
redibuixat podrà fer-se en C++ més ràpidament»*): abans, cada frame d'un dit demanava dotze trossos de la targeta i pintava el carrer, la
gota, la destinació, la persona, l'escala, tres quadres, la càpsula i el crèdit des de Lua —una crida al pont per cada cosa i una taula
de camps caminada abans de cada una— i el mapa responia quan el dit marxava. El dibuix és del nucli des de la 1.1.30
(`kernel/mapview.cpp`), els trossos es descodifiquen **una vegada en un cau que és de tot el sistema** i un frame del dit és una crida.

**El control no té estat propi**: el mapa del vidre és el que diuen els seus camps, o sigui que una pàgina que el mou escriu dos
números i presenta. Els camps són:

| Camp | Què és |
| --- | --- |
| `lat`, `lon` | el mig del mapa, en graus (amb decimals: és el que `pan` i `zoom_by` tornen) |
| `zoom` | el nivell, de 3 a 18 |
| `tiles`, `look` | la carpeta dels trossos (`/data/<id>/tiles` si no es diu) i la capa, que és una carpeta de mirades del mateix món (`ink`) |
| `buttons`, `scale`, `credit`, `search` | si el control dibuixa els quadres del cantó —el zoom, la diana, la roda dentada i les capes—, la barra dels metres, el crèdit de la llicència i la càpsula de la cerca (tots certs) |
| `credit_text` | **de qui és el dibuix** (1.1.52): el text del crèdit de la capa que es mira —una capa humanitària i una de topogràfica tenen llicències distintes—. Si no es diu, el posa el control amb el de la capa de `look` (docs/40) |
| `follow` | la diana del cantó, plena quan el mapa va amb la persona |
| `results_h` | l'alçada del paper que es pinta sota la càpsula per a la llista de respostes d'una cerca |
| `pin_lat`, `pin_lon` | la gota del lloc que una cerca ha trobat, o `nil` |
| `goal_lat`, `goal_lon` | la destinació, amb la seva línia de punts, o `nil` |
| `mark_lat`, `mark_lon`, `mark_course`, `mark_moves` | la persona: on és, cap a on camina i si camina (la ratlla de la marca) |
| `way` | el carrer que una cerca ha trobat: una llista de punts `{lat=, lon=}` o una llista de llistes, amb un salt entre dues llistes |
| `have`, `needed` | el que el darrer dibuix ha pogut pintar i el que calia, per a la franja de sota |

Els mètodes:

| Crida | Què fa |
| --- | --- |
| `map:pan(dx, dy)` | el dit empenya el paper: el mig se'n va cap al cantó contrari i tornen el `lat` i el `lon` nous (que també queden als camps) |
| `map:zoom_by(steps)` | el zoom sobre el que es mira, amb el mig quiet; torna el nivell nou |
| `map:hit(x, y)` | què hi ha sota un dit: `'plus'`, `'minus'`, `'follow'`, `'lens'`, `'search'`, `'results'`, `'gear'`, `'layers'`, `'map'` (amb les coordenades del lloc) o `'none'` |
| `map:pump()` | **un torn de la cua dels trossos, que és del control** (12/12): encua el que la vista troba a faltar, la corona del look-ahead quan la vista ja està servida, baixa **un** tros com a molt i, quan no hi ha res a baixar, puja un tros de la targeta a la memòria. Torna `{pending=, arrived=, warmed=, x=, y=, z=, said=, worked=}`, que és el que la franja de sota diu (docs/40). **`arrived` és un tros que la vista demanava i no un de la corona**: els del look-ahead i els d'una vista que ha marxat es baixen igual i no fan repintar la pàgina, perquè al vidre no hi canvia res. **I un tros que ja era a la targeta conta com a arribat** (1.1.59): no s'ha demanat res a la xarxa i el mapa el pot pintar de seguida, o sigui que una vista que es torna a mirar s'omple en un segon en comptes de quedar-se amb forats fins que la cua es buida |
| `map:layers()` | **les capes del servidor**, com `{name=, url=, gamma=, credit=}`: el nom, l'adreça (amb tres `%d`), el to i el crèdit de cada estil sense clau. La pàgina en fa el menú (docs/40) |
| `map:missing()` | els trossos que falten, el més a prop del mig primer, com `{z=, x=, y=}`: és el que `pump()` llig, i una pàgina no l'ha de cridar |
| `map:warm()` | un tros de la tira de fora, a la memòria abans que el dit hi arribi (un per crida, i `true` quan n'ha carregat un): també ho fa `pump()` |
| `map:proj(lat, lon [, zoom])`, `map:unproj(x, y [, zoom])` | el món i el mapa: trossos de 256 píxels amb el zoom del control quan no se'n diu cap |
| `map:metres(lat [, zoom])` | quants metres fa un píxel, que és el número de la barra |
| `map:cache([forget])` | quants trossos té el cau del sistema (i el buida amb `true`) |

- **El mapa que segueix el dit no és el que aquesta placa fa, i és el bus** (l'amo: *«el drag es un error no havía pensat que el panell
  eink i el panell tàctil comparteixen bus... posa'l deshabilitat per defecte»*): el control sap moure el paper a cada frame i pintar-lo
  amb la passada ràpida (`du`), i és el que es va mesurar a l'emulador —quatre passades de 267-349 ms en un drag d'1,3 s, amb la franja
  de sota quieta mentre el dit camina, perquè dues caixes que es toquen són una de sola i el nucli no gosa una `du` de tot el vidre—,
  però **el GT911 i el panell de la tinta pengen del mateix bus**: pintar mentre el dit camina és escriure al vidre i preguntar al
  tàctil a la mateixa estona. O sigui que **l'app Map arrossega amb el `drag` i prou** (`kFollowTheFinger = false` a la pàgina): el dit
  camina sense que es pinti res i el mapa es mou quan marxa, amb **una sola passada neta**, que és el que la pàgina feia abans del
  control. Una altra placa, o una altra pàgina, ho pot demanar posant-ho a `true`.
- **El gest és del sistema però el camí també**: des de la 1.1.30 `touch.gesture()` diu **`move`** a cada frame que el dit camina
  —amb el tros de camí des de l'última lectura— i **`drag`** quan el dit marxa, amb tot el camí del contacte. Una pàgina que mou el
  que hi ha sota el dit llegeix `move`; una que només vol el lliscament ja tenia `drag` i no canvia. **Avui cap pàgina el llegeix**
  (el mapa no, pel bus), i és una informació que el nucli dona i que no costa res a qui no la vol.
- **Els dos quadres de sota són els de l'app i el control només els dibuixa** (1.1.31): la **roda dentada** a baix a l'esquerra —i
  l'escala gràfica puja per sobre seu, perquè el número ja era allà— i les **capes** a la dreta, sota el «menys». El control diu quin
  dels dos ha tocat el dit (`'gear'`, `'layers'`) i **no fa res més**: la vista del cau i el menú de les capes són de la pàgina
  (docs/40). Una placa que no els vulgui posa `buttons = false` i prou.
- **La capa es tria i es desa** (1.1.31): `look` és la carpeta dels trossos, o sigui que canviar de capa és canviar de carpeta i el que
  el menú d'una app ha de llistar és **el que hi ha a la targeta** —una mirada que no hi és no té cap tros—; la pàgina que la tria la
  desa amb la vista perquè una persona la trobi en tornar (docs/40, docs/45).
- **Els trossos es toquen i no es trepitgen** (1.1.41, l'amo: *«el mapa surt amb talls, com mal alineat»*): la posició d'un tros és
  `floor((tx - left) * 256 + 0.5)` i, com que el pas entre dos trossos és exactament 256, **el fraccionari no compta**: dos veïns
  cauen sempre 256 píxels l'un de l'altre i el dibuix passa d'un a l'altre sense costura. El que ho trencava era **una relliscada a
  píxel parell** que venia d'un camí ràpid d'una altra primitiva (`image_row`, que copia files senceres) i que **arrodoneix cap a
  zero**: `-101 % 2` és `-1` i `155 % 2` és `1`, o sigui que el tros de l'esquerra es movia un píxel a la dreta i el de la dreta un
  a l'esquerra i dos veïns es trepitjaven dos píxels —una osca a la costura i la lletra d'un carrer escrita dues vegades—. Aquest
  control va per `canvas_bitmap` i no per aquell camí, i el tros va **on l'aritmètica diu, amb la vora senar o parella que toqui**
  (docs/30, docs/90). El cas `test_the_tiles_of_a_map_are_joined_and_do_not_overlap` ho mesura amb un tros de tinta, un de paper i
  la columna on es troben.
- **El tros de la vora es llegeix per la seva columna** (1.1.42, i és la segona meitat del mateix símptoma): el tros de l'esquerra
  d'una vista **comença en un píxel negatiu** (`px = -68` a la vista del Passeig de Gràcia) i el de dalt en una fila negativa, i el
  blit (`canvas_bitmap`) els ha de llegir **per la columna i la fila que cauen dins del canvas**. El que feia era retallar contra la
  caixa de repintat **sense avançar l'origen**: `clip_to_redraw` li deixava `x = 0` i `w = 101` i el blit ho llegia com si el tros
  comencés a la seva columna zero —o sigui que la primera columna del fitxer anava a la vora del vidre i la resta del tros es
  desplaçava 155 píxels—. Al vidre es veia el que l'amo va dir: *«el mapa surt amb talls, com mal alineat»*, amb la vora esquerra i
  la fila de dalt diferents de la resta del mapa. Ara el retall contra el canvas, contra el marc del control i contra el que el
  control deu **camina també `from_x`/`from_y`**, i el cas `test_the_tile_of_the_edge_is_drawn_from_its_own_column` ho mesura amb un
  tros de tinta, un forat de paper a la columna 200 i una tira d'un altre to a les sis últimes files (docs/30, docs/90).
- **El que va damunt del mapa es torna a compondre després del mapa** (1.1.42): `ui.map` és un control amb buffer propi i dibuixar-lo el
  compon sobre la pàgina —el paper de la càpsula de la cerca hi passa a sobre—, i un control de sobre només es compon quan té càrrega
  pròpia: una caixa de text que hi hagi a sobre s'ha de tornar a demanar (`caixa:invalidate()`) després de cada `the_map:draw()`, o el
  que hi havia escrit al vidre desapareix fins que un dit la toca. És el que li passava al nom de la cerca del mapa, que hi era a dins i
  no es veia (l'amo: *«la caixa de text del mapa no es pot utilitzar»*, docs/30, docs/90).
- **Els trossos són del sistema**: el cau són trenta trossos descodificats a la memòria que no és el heap (`extra_memory`, el mateix
  que les sessions) i **el comparteixen tots els mapes de totes les apps**; la targeta només es llegeix pel que no hi és, i el que
  s'ha baixat no es borra mai. Un tros que no té la mida del format o que no és `ICS1` no es pinta i no es queda al cau.
- **I tot el que el mapa compta és al mateix bloc** (1.1.33): els trossos, els trenta llibres del cau, la llista dels que falten i
  les dues files de píxels d'un carrer —i els punts del carrer que el pont copia, quatre kilobytes— **no són a `.bss`**: són en un
  sol bloc de la PSRAM demanat la primera vegada que un mapa es dibuixa. La 1.1.30 els va posar a `.bss` i el link de la banda del
  Paper va dir que no (`dram0_0_seg overflowed by 2912 bytes`), perquè el DRAM d'aquella placa està ple fins a l'últim byte
  (docs/75). Una pàgina que no dibuixa cap mapa no paga res, i `map:cache(true)` no torna el bloc: el buida.
- **El que el control no fa és demanar**: el que li falta ho diu a `missing()` i la pàgina baixa **el disc primer i la xarxa després**,
  amb la política del servei en un sol lloc —una petició per segon, res de baixades per endavant i el crèdit a la vista—, que és el
  que la recepta dels trossos de l'OpenStreetMap demana (docs/40, docs/70).

### `UILabel`: una línia de text dins d'un marc

**Un label és un control sense vista** (`ui.label(w, h)`): el seu marc és la vora que talla el text i el
fons que pinta, i no gasta cap byte de píxel. Es posa amb `place`, s'afegeix a un pare amb `add` i el pinta
`ui.present` com qualsevol control.

| Camp | Valor | Què fa |
|---|---|---|
| `label.text` | cadena o `nil` | El text. Canviar-lo per un altre de diferent demana un redibuix |
| `label.color` | 0–15 | El nivell del text (0 negre, 15 blanc) |
| `label.background` | 0–15 (15 per defecte) | El nivell del fons del marc; el label és opac |
| `label.align` | `"left"`, `"center"`/`"centre"`, `"right"` | L'alineació horitzontal |
| `label.valign` | `"top"`, `"middle"`, `"bottom"` | L'alineació vertical |
| `label.scale` | 1–16 (1 per defecte) | La mida del cos, com el `scale` de `ui.text` |
| `label.lines` | 0–8 (1 per defecte) | **Quantes línies pot fer el text** (0.200.67). `1` talla amb `...`; de `2` en amunt trenca per l'últim espai que hi cap i continua a sota, i l'última línia diu amb `...` que el text segueix; **`0` és el text sencer**, tantes línies com calgui, i llavors el marc l'ha de mesurar l'app amb `ui.wrap_height` |

- **La cara és la del canvas**: `label:font(f)` (o `label:font(nil)` per la del sistema) li posa una cara de
  `ui.load_font`; el label la fa servir per mesurar i per dibuixar. **I el control en guarda el número i no l'objecte**
  (0.177.1): si l'app dona la cara mentre el control encara l'ha de dibuixar —o deixa que el recollidor de Lua se
  l'emporti, que és el mateix—, el control passa a pintar amb la cara del sistema i no ho diu enlloc. Una cara que una
  pàgina fa servir viu tant com la pàgina, i es dona **després** dels controls (docs/75).
- **Si el text no hi cap, s'acaba amb `...`**: es queda el prefix més llarg que, amb els tres punts, cap a
  l'amplada del marc; si ni els punts hi caben, els punts són el que es dibuixa i el marc els talla.
- **I amb `lines` el text continua a sota** (0.200.67): el trencament és el del paràgraf d'una caixa de text —l'últim
  espai que hi cap— i el bloc de línies es col·loca pel `valign` (cada línia, pel `align`). **`lines = 0` és el text
  sencer**: ni una lletra fora del marc, i per això l'app mesura el text abans de fer el control amb `ui.wrap_height` i
  li dona aquesta alçada (és el que fa el llançador amb el nom de cada app, 0.200.67).
- **I el default era un altre** (1.0.4): la taula de dalt diu que `lines` val **1** quan l'app no en diu res, i el que el
  bind feia era llegir un camp que no hi era i quedar-se amb el **zero** de `lua_tointeger` — o sigui que **tota label
  d'aquest sistema feia wrap** sense que ningú ho hagués demanat, i el text que no hi cabia sortia partit en dues línies
  dins d'un marc d'una (vist a l'app Wi-Fi: el nom d'una xarxa en dues tires dins d'una fila, l'amo: *«el text es massa
  gran per el tamany de les cel.les»*). Una app que vol el text sencer ho diu amb `lines = 0`, i `home_eink` és l'única
  que ho fa (docs/30, docs/90).
- **Només es redibuixa quan cal**: el label neix amb el senyal de dibuixar-se, i després només quan canvia el
  text —o el color, el fons, l'alineació, la mida o la cara— i només si el valor és diferent. Un
  `ui.present` sense canvis no crida el seu `on_draw`. Quan la vista es torna a fer (una rotació o un
  `ui.resize`), l'app rep `on_resize` i torna a fer els labels, que es dibuixen una vegada.
- **El fons és opac a posta**: el control sense vista escriu al canvas que el conté i el seu marc no té
  transparència; un label sobre un panell fosc vol `label.background` del nivell del panell (docs/90).
- **Es pinta amb `du`** —és un control i no fa cap promesa sobre el panell— i **la qualitat de la pàgina la
  tria el sistema** al `present` (0.179.5): un label és una pàgina de text en miniatura i el que ha de quedar
  net és el que el sistema sap del vidre, no una suposició del control (docs/50, docs/90).
- `label.on_draw` és una funció del sistema; una app que la canviï deixa de tenir un label i té un control
  normal.

```lua
local title = ui.label(220, 32)
title.text = 'Hola, món'
title.align = 'center'
title.valign = 'middle'
title.color = 0
title.background = 15
title:place(20, 20)
title:font(face)          -- una cara de ui.load_font, o nil per la del sistema
ui.present()
```

El que fa un `UILabel` és el text d'una pàgina: canviar-ne el text o el color en dibuixa un, i un present
sense canvis no dibuixa res.

### `UIButton`: un marc amb un fill a dins

**Un botó és el primer control que és un contenidor amb un marc** (`ui.button(w, h)`): pinta un fons i una
vora, i el seu fill és un altre control —un `UILabel`, per exemple— que es posa amb `button:add(fill)` i
que es dibuixa **després** del botó i **tallat al mateix marc**. El fill no gasta cap byte propi i les
seves coordenades són les del botó, no les de la pàgina. **També és el primer control que rep una
persona**: el sistema el pot enfocar, prémer i clicar amb el dial de la placa o amb un dit al vidre, i
l'app només diu què vol dir el clic (docs/30, docs/90).

**I el fill que no es veu és el que té buffer** (0.200.45): un `ui.label` de fill es pinta a la pàgina i surt
després del marc, però **un `ui.canvas` de fill no** — el seu buffer es compon abans que el botó pinti la cara, o
sigui que la marca queda tapada i, si la composició cau a la banda, en surt només un tros. **Una tecla que ha de
portar un dibuix es pinta ella mateixa** i no és cap botó: el coixí del `mastermind` és sis marcs de paper amb la
fitxa del seu valor a dins, pintats amb les mateixes primitives que el tauler, i el dit el llegeix per geometria
(`ui.touch`), que és el que feia igualment perquè aquelles tecles no eren parades del dial (l'amo: *«no usis
numeros als botons d'abaix, usa els simbols escollits per l'usuari»*).

| Camp | Valor | Què fa |
|---|---|---|
| `button.background` | 0–15 (15 per defecte) | El nivell del fons del marc |
| `button.border` | 0–15 (0 per defecte) | El nivell de la vora |
| `button.title` | cadena o `nil` | **El mot del botó, pintat pel botó mateix** i centrat al que queda del marc: el mesura i el dibuixa amb la cara del control (`button:font(f)`), el talla amb `...` com un label, i **canvia de tinta amb l'estat** —el `color` quan està tranquil i el nivell del fons quan el focus o un dit l'inverteixen—, que és el que un fill posat a sobre no sap fer (0.173.0, docs/45) |
| `button.tag` | cadena o `nil` | Una etiqueta petita dins d'un requadre a l'esquerra del `title`, amb la mateixa tinta i la mateixa cara |
| `button.color` | 0–15 (0 per defecte) | El nivell del `title` i del `tag` |
| `button.scale` | 1–16 (1 per defecte) | La mida del `title`, com el `scale` d'un label |
| `button.primary` | `true` o `false` (fals per defecte) | El marc del botó fa **tres** píxels en comptes d'un |
| `button.pressed` | `true` o `false` (fals per defecte) | Mentre és cert, **el relleu s'inverteix** i el botó sembla enfonsat |
| `button.focused` | `true` o `false` (fals per defecte) | **L'estat del focus**, que porta el sistema: mentre és cert, el marc pinta **una pausa de dos píxels i una banda de set** —el doble marc del control seleccionat—, negra sobre fons clar i blanca sobre fons fosc |
| `button.focusable` | `true` o `false` (cert per defecte) | Si el dial i el tàctil poden aturar-s'hi. Un botó amb `false` continua pintant-se i pot rebre clics de l'app, però no entra al recorregut del sistema |
| `button.framed` | `true` o `false` (cert per defecte) | **Sense vores i sense ombra** (0.185.0): el paper de la seva pàgina és la cara del botó i la tinta és només el contingut. **S'enfonsa girant-se**: amb el dit a sobre la cara va a la tinta i la marca al paper, que és el mateix senyal que ja gastava un botó seleccionat |
| `button.icon` | un mot o `nil` | **Una marca del sistema en lloc de la paraula** (0.185.0): `back` (el xevró que torna, 0.189.33), `close` (creu), `settings`
(roda dentada), `home` (la casa, 0.189.139), `reboot` (fletxa circular), `poweroff` (el símbol d'apagar), `deepsleep` (la
lluna, 0.189.25), **`lock`** (el candau, 0.189.150) o **`plus`** (el més, 1.1.46). La dibuixa el nucli, en dos nivells i de la mida
de la cara, i **un mot que no és del joc no en dibuixa cap** |
| `button.icon_side` | `'above'`, `'left'` o `'right'` | **On va la marca quan el botó també porta paraula** (0.185.3): a sobre (`'above'`, per defecte), a l'esquerra del títol o a la dreta. La marca es queda un quadrat de l'alçada de la cara i la paraula es centra a la resta, o sigui que en un botó més ample que alt les dues coses van de costat. **Un botó sense títol té la marca al mig** i aquest camp no es llegeix |

- **El títol es queda setze píxels a cada banda** (0.200.36): la paraula es centra dins de `width - 32`, que és el mateix marge
  que guarda el `tag`, i un botó que no hi arriba **talla el mot amb `...`**. Deu tecles en una fila de 540 píxels deixen catorze per
  a la xifra i surten tallades; cinc per fila la deixen sencera. És el que va fer que el sudoku i el kakuro posessin el teclat en
  dues files de cinc en comptes d'una de deu (docs/30, docs/90).
- **Un botó sense vores és la seva marca** (0.185.0, l'amo: *«vull que siguin UIButton, però sense vores (afegir propietat al botó
  si no la te ja) i amb una imatge/icona com a contingut»*): `framed = false` treu la vora i l'ombra, i `icon` hi posa una de les
  setze marques que el sistema sap dibuixar, de manera que una clau de la targeta de la barra i un botó d'una app són **el mateix
  control** amb la mateixa marca. Al vidre, quiet, es veu només el dibuix; amb el dit a sobre, la cara es gira —tinta de fons i
  marca de paper—, que és el senyal que aquest sistema ja fa servir per a un botó seleccionat.


| Callback | Què fa |
|---|---|
| `button.on_click(self)` | El clic del centre o d'un dit a sobre. Si existeix, és el que es crida |
| `button.on_activate(self)` | El mateix clic quan no hi ha `on_click`; és el nom genèric per a un control que no és un botó |
| `button.on_focus(self, focused)` | Quan el dial o el tàctil mouen el focus: arriba (`true`) o se'n va (`false`). El primer control d'una pàgina ja neix enfocat, i per això el seu `on_focus` no es crida en crear-lo |
| `button.on_long(self)` | **El dit que s'hi està** (0.189.161, l'amo: *«al fer polsació llarga a Home sobre una app: Inicia l'app App Info amb l'app de paràmetre»*): un contacte que dura un segon sense caminar és un `long` per al sistema i arriba aquí, i **substitueix el clic** —el control que el porta no fa res més amb aquell contacte: ni `on_click`, ni gir de pàgina, ni anell—. Un control que no el porta no canvia gens. És el gest del llançador sobre una cel·la, que obre la fitxa de l'app demanada |
| `box.on_swipe(self, rows)` | **El gest d'una caixa de diverses línies** (0.88.0): un dit que recorre la caixa mou la finestra `rows` files —el sistema escriu `top` i presenta la pàgina— i l'app ho sent aquí, per dir on és dins del fitxer. Registrar-lo és el que encén el gest: sense aquesta funció el dit hi posa el cursor i no hi ha swipe |
| `box.on_move(self, cursor)` | **El cursor mogut per les tecles del dial** (0.116.0): un cop la caixa ha estat entrada amb el centre, les dues tecles del dial són el cursor —una lletra en una línia, una fila en un camp de diverses— i l'app ho sent aquí per dir on és (la línia de sota la pàgina). El sistema ja ha escrit `cursor` i `top` i pinta el bloc; l'app no ha de presentar |

- **Una cara de bits és de setze per setze, i una taula es pot fer d'una font de debò** (2/11, 0.55.0). La cel·la
  era de vuit per vuit —el que demanava una 5 × 7 doblada— i ara és de **setze per setze amb dues bytes per
  fila** (`kGlyphRowBytes`), perquè setze columnes no caben en un byte: el bloc d'una cara passa de 768 a
  **3 072 B** i el que no canvia és el camí que el dibuixa. I per tenir una lletra gran, arrodonida i amb
  majúscules i minúscules sense pagar un rasteritzador a cada pàgina, hi ha **`tools/ttf_to_lfont.py`**:
  converteix un `.ttf` en un `.lfont` a una mida triada (Pillow, el glif centrat a la cel·la perquè la taula és
  d'amplada fixa, el traç opcional) i refusa el que no cap a setze. El preu de la taula fixa: cada glif ocupa tota la cel·la, o sigui que un
  text amb una `.lfont` és més ample que el mateix text amb el `.ttf` (169 px contra 138 per a
  `Handgloves`), i per això les dues cares existeixen.

- **El marc del botó té pes** (3/11, 0.56.2). Tres píxels de vora en un botó més gran de 24 (dos en un
  de petit, un en un xip), el relleu **un píxel més prim que la vora** (d'un píxel en un xip), el forat de
  premut amb tantes anelles com la vora. Un filet lleuger llegeix com una caixa dibuixada al voltant d'una
  paraula; un marc amb pes llegeix com una cosa que un dit pot prémer (docs/50, docs/90).

- **I el focus és el doble marc més fort de la pàgina** (3/11, 0.56.2): després de la vora, els **dos píxels
  del relleu fan de pausa** i aleshores ve una **banda de set píxels** —la vora i quatre— del color que no es
  pot confondre, i el cos torna a dins. Un anell que només dobla la vora es llegeix com una vora més gruixuda
  i no com «aquest és el que té el focus»; la pausa és el que diu que hi ha dos elements i que el de dins és
  el focus. I com que el canvi de focus és un canvi d'estat de la pàgina, el que hi havia s'ha de **rentar**:
  un `du` hi deixa l'anell anterior a un quart de la tinta, que és un anell gris que ningú no ha demanat. Ho fa
  el sistema tot sol amb el present del focus (`gl16`, que neteja i no fa cap flaix) i una app que presenti
  sense dir la qualitat rep el mateix (docs/50, docs/90).

- **La pàgina dels botons ja no porta una taula de bits** (3/11, 0.56.2): una pàgina de botons carrega
  **Lato Black** d'un `.ttf` d'outlines retallat a l'ascii imprimible (`pyftsubset --unicodes=U+0020-007E`,
  **19 340 B**, la llicència OFL al costat, `/res/LICENCE-lato.txt`) i dibuixa els vuit labels a **24 px**
  (`scale = 3`), el títol a 32 i les notes a 16, amb el mateix tipus de lletra. És una **rodona** de debò —el
  `g` té noranta-un punts i és el glif que va fer falta tallar amb menys trossos de corba— i una cara
  d'outlines és **proporcional**: les amplades surten de la taula del fitxer i el text no té la respiració de
  la cel·la fixa; el preu és que el nucli ha de dibuixar cada glif, i per això les dues cares conviuen
  (docs/85).

- **El botó té forma i volum, i el focus no es pot perdre de vista** (2/11, 0.51.0): el marc és una **caixa
  amb els cantons rodons** (dotze píxels, i mai més d'un terç del costat més petit — un botó que és tot cantó
  és una pastilla i no un botó), amb una vora de dos píxels —tres en un botó de pàgina des de la 0.56.2—. A
  dins hi ha el **relleu**: una aresta clara a dalt i a l'esquerra i una ombra a baix i a la dreta, i **mentre
  es prem les dues canvien de lloc**, que és tota la diferència entre un botó que surt i un que s'enfonsa. **I
  el relleu és paper i tinta i no un gris** (0.85.4): un cos clar no té aresta més clara i la seva ombra és
  tinta, i un cos fosc té lluentor de paper i cap ombra —una aresta de grisos (`fons ± 4`) era un control que
  demanava el rentat de setze nivells i que deixava un fantasma gris quan es movia—. El **focus és un anell**
  cinc passes endins, en el nivell que no es pot confondre: negre sobre un botó clar i blanc sobre un de fosc.
  És un píxel de tinta i no un degradat, perquè el que es veu és una aresta. El gruix de la vora i el de
  l'anell són els de la 0.56.2, més amunt.
- **El fill és un control de debò**: `button:add(label)` el treu del pare anterior i el posa dins del botó;
  `label:place(x, y)` passa a comptar-se en píxels del botó. `button:add` i `button:place` són els
  mateixos mètodes de qualsevol canvas (docs/30).
- **El marc és opac i el fill va a sobre**: el botó s'ha de pintar abans que el fill, i el fill s'ha de
  tornar a dibuixar quan el marc canvia; si no, el fons nou taparia el label. El nucli ho fa sol: quan un
  `UIButton` es redibuixa, invalida els seus fills i el present els torna a pintar. Un fill amb fons opac
  —com un `UILabel`— ha de portar el mateix nivell que `button.background` si es vol que el botó es vegi
  sencer.
- **El sistema és qui té el focus i el `pressed`**: el primer control enfocable d'una pàgina neix amb el
  focus; `amunt`/`esquerra` van a l'anterior, `avall`/`dreta` al següent i `centre` és Enter, amb la
  volta completa. El sistema llegeix el `spot` del HAL i no el número de la tecla, i una placa d'una sola
  tecla només té el centre. Si l'app canvia `pressed` per ensenyar un estat, el sistema el torna a deixar
  anar quan el clic acaba; `pressed` és estat i no un esdeveniment.
- **El tàctil és el mateix event**: baixar un dit sobre el control l'enfoca i el deixa premut, moure's
  fora l'aixeca i tornar-hi el torna a prémer, i aixecar-lo a dins el clica. Les coordenades són les de la
  vista —les mateixes que dona `touch.read()`— perquè `touch::poll` ja les ha girades i desplaçades abans
  de passar-les al control; el primer dit és el que mana.
- **Un control que no és un botó també pot ser polsable**: qualsevol control amb `focusable = true` entra
  al mateix recorregut i pot rebre `on_activate`. Com que un `ui.control` no té un dibuix de focus propi,
  l'app el pot pintar mirant `focused` al seu `on_draw` (docs/90).
- **Una pàgina amb controls no es tanca amb tres tocs del centre**: el centre és Enter, i el sistema no
  pot tenir les dues coses alhora. La sortida d'emergència segueix sent `ESC` i un control `Quit` de
  l'app (docs/30).
- **El botó no té text propi**: el text és un `UILabel` fill, amb la seva cara, el seu color i la seva
  mida. Això és el que permet un botó amb dues línies, una icona dibuixada o qualsevol altre control a
  dins.
- `button.on_draw` és una funció del sistema; si una app la canvia, deixa de tenir el marc de botó i té un
  control normal amb el seu propi dibuix.

```lua
local button = ui.button(240, 100)
button.background = 0
button.border = 15
button:place(20, 20)

local label = ui.label(220, 80)
label.text = 'A label inside'
label.color = 15
label.background = 0
label:place(10, 10)
button:add(label)

button.on_focus = function(self, on)
  console.print('focus: ' .. tostring(on))
end
button.on_click = function(self)
  console.print('clicked')
end

ui.present()
```

Vuit labels de la mateixa cara —Lato Black, la del títol i les notes— a **tres tamanys** (16, 24 i 32 px)
dins de **vuit botons blancs** és el que fa una pàgina de botons. El vuitè es prem i es deixa anar amb
un `gc16` que neteja el forat, el focus es renta quan es mou, i els comptes de la consola mostren que un botó
que canvia també torna a dibuixar el seu fill.

### `UICheckbox`: la càpsula d'un interruptor i l'estat

**Un checkbox és una fila** (`ui.checkbox(w, h)`): **la càpsula d'un interruptor** a l'esquerra i, a la dreta, el
lloc de les paraules que diuen què es marca. Les paraules són un `UILabel` fill que es posa amb `cb:add(etiqueta)`,
exactament com el text d'un botó, i es col·loca amb **`cb:box()`** —els píxels que ocupa la càpsula més els dos de
l'anell del focus a cada costat, que són del nucli i no un camp—. El marc del control és la fila i el que dibuixa és
la càpsula que hi ha a dins (docs/30, docs/90).

| Camp | Valor | Què fa |
|---|---|---|
| `checkbox.background` | 0–15 (15 per defecte) | El nivell de la fila, que és **opaca**: les paraules s'hi posen a sobre |
| `checkbox.border` | 0–15 (0 per defecte) | El nivell de **la tinta de la càpsula**: el marc i el botó quan està apagada, i la banda sencera quan està encesa |
| `checkbox.mark` | 0–15 (0 per defecte) | **No fa res**: el clipart és d'un sol color i el blanc del botó és el forat de la imatge, que és el paper de la fila (0.189.90) |
| `checkbox.checked` | `true` o `false` (fals per defecte) | **L'estat**: l'app el llegeix i l'escriu, i el clic del sistema el gira |
| `checkbox.pressed` | `true` o `false` | **Baixa la càpsula un píxel**, com la cara d'una tecla: un tercer dibuix de l'interruptor per al dit diria un estat, i l'estat no és el dit (0.189.90) |
| `checkbox.focused` | `true` o `false` | L'estat del focus, que porta el sistema: **l'anell de fora** (dos píxels de banda i un de pausa). **No inversa els tons**, perquè una càpsula girada diria el contrari del que diu (0.189.90) |
| `checkbox.focusable` | `true` o `false` (cert per defecte) | Si el dial i el tàctil s'hi aturen |

| Callback | Què fa |
|---|---|
| `checkbox.on_change(self, checked)` | El clic, **després** de girar l'estat: `checked` és el que hi ha ara |
| `checkbox.on_focus(self, focused)` | El mateix que el d'un botó: el focus arriba i se'n va |

- **El clic vol dir una cosa i la fa el sistema.** Un checkbox **no crida `on_activate` ni `on_click`**, perquè
  el seu clic ja té un significat. El camp `checked` ja val el que ha de valer quan arriba `on_change`, i per
  això una app que només escolta no pot deixar el dibuix i l'estat dient coses diferents. Una app que havia de
  girar-la ella seria una app que se'n pot oblidar, i un checkbox que no marca la pàgina és un checkbox que ha
  mentit (docs/30, docs/90).
- **La càpsula és del nucli i es mesura amb `cb:box()`.** És **el caràcter del clipart** i no un dibuix del nucli:
  les dues imatges —`U+F204 TOGGLE OFF` i `U+F205 TOGGLE ON` de Font Awesome— les rasteritza
  `tools/make_toggle_mark.py` a una taula de bits de **60 per 40** píxels, i el nucli només tria quina de les dues
  posa. `cb:box()` és aquests 60 més **quatre píxels d'aire**, dos a cada costat, on hi cap l'anell del focus: un
  control no pot pintar fora del seu marc (0.189.90, docs/30, docs/50).
- **L'estat és la imatge i no una creu** (0.189.90, l'amo: *«el checkbox és massa bàsic»* i després *«enlloc d'un
  checkbox clàssic vull un en forma de càpsula, una banda buida i l'altre negre. Si es posa "Si" es tot negre si es
  "No" surt farcit de blanc»*): apagada, la càpsula és **plena de blanc amb el marc d'un píxel i el botó de tinta a
  l'esquerra**; encesa, és **tota de tinta amb el botó foradat a la dreta**, i pel forat es veu el paper de la fila.
  Dues imatges del mateix caràcter, i cap dibuix a mà.
- **El focus és l'anell i no una inversió**, i és l'única cosa d'aquest control que no és el clipart: un botó gira la
  cara perquè no té estat propi, i un interruptor sí —girat, la banda negra d'encesa seria la banda blanca
  d'apagada mentre el dial hi és a sobre—. L'anell és el que el sistema ja dibuixa fora d'un control, dues píxels de
  banda i un de pausa. La fila és de l'app, i una app que vulgui que les paraules diguin el focus les pot pintar al
  seu `on_focus`; si la càpsula va dins d'un botó amb el cercle, el fill intercanvia els seus tons sol (0.101.0,
  docs/30, docs/90).
- **La fila és opaca, com el marc d'un botó**: les paraules es componen després del checkbox i queden tapades
  pel fons nou, o sigui que un checkbox que es redibuixa **invalida els seus fills** i el present els torna a
  pintar (docs/30, docs/90).
- **Es pinta amb `du`** i el canvi el renta el present que el sistema tria (0.179.5): una càpsula encesa és molta
  tinta i una d'apagada és un marc, però una càpsula que s'ha girat deixa el fantasma d'abans i el que el neteja és
  el que el sistema sap del vidre (docs/50, docs/90).
- `checkbox.on_draw` és una funció del sistema; si una app la canvia, deixa de tenir un checkbox i té un control
  normal amb el seu propi dibuix.

```lua
local cb = ui.checkbox(300, 48)
cb:place(20, 80)
cb.checked = true

local words = ui.label(230, 40)
words.text = 'The clock'
words.scale = 2
words.valign = 'middle'
words:place(cb:box() + 12, 4)   -- després de la caixa, que és el que diu cb:box()
cb:add(words)

cb.on_change = function(self, on)
  console.print('clock ' .. tostring(on))
end
ui.present()
```

Una pàgina de cinc files: **les paraules dins de cada fila**, una fila que **neix marcada**, una que el dial
**no pot tocar** (`focusable = false`, i el recorregut del sistema la salta), una de fosca amb la X i la vora
blanques, i una línia que compta quantes estan enceses. Cada canvi diu a la
consola el nom i l'estat nou, i la pàgina es renta perquè l'anell que s'ha mogut no hi deixi el rastre: la
qualitat la tria el `present` del sistema (0.179.5).

### `ui.progress`, `ui.slider` i `ui.row`: el que dibuixa el sistema (0.69.0)

**Cap control no es dibuixa en Lua.** Una app diu els camps, col·loca el control i decideix quan la pàgina va al
vidre; cada píxel —la pista, el botó, el número, la X, el marc invertit del focus— el posa
`lib/kernel/src/ui.cpp`. És el que fa que dos apps tinguin els mateixos controls, i el que permet que una pàgina
de controls costi un repintat i no un per control (docs/30, docs/90).

| Control | Camps | Enfocable |
|---|---|---|
| `ui.progress(w, h)` | `value` (0 a 100, o **−1 = encara no ho sé**), `background`, `border`, `track` (la pista), `fill` | **no**: una barra no és una cosa que es prem |
| `ui.slider(w, h)` | `value`, `min`, `max`, `step`, `suffix` (el `%`), `background`, `border`, `track`, `fill`, `text`, `scale`, `editing` | **sí**: un cop entrat amb el centre, les fletxes mouen el número i `on_change(self, value)` avisa, amb el camp ja escrit; fora, les fletxes caminen el dial. **I un dit al tub hi posa el número on ha caigut** (0.192.34), amb la mateixa geometria amb què es dibuixa el botó del tub: una placa amb vidre i una sola tecla no té dial, i un control que només el dial mou és un control que ningú no pot canviar |
| `ui.row(w, h)` | `title`, `detail`, `subtitle`, `text`, `dim`, `background`, `scale`, `marked`, `separator` | **no**: una fila és el dibuix d'una llista |

- **El número d'un slider és del control**: mentre té el focus, les fletxes el mouen de `step` en `step` i al
  final del recorregut **la tecla torna al recorregut del dial** —que és el que impedeix que una pàgina amb un
  slider sigui un cul-de-sac—, i això ho fa el sistema, no l'app (docs/30).
- **Una barra que diu alguna cosa sempre ensenya alguna cosa**: un per cent d'una barra ampla és una punta
  rodona i no un píxel de res, i un `value` negatiu deixa la pista sola perquè una pàgina que ensenya la barra
  plena abans de saber res és una pàgina que menteix.
- **Una fila marcada s'inverteix, no s'engriseix**: a setze nivells, «aquesta és la que està triada» ho diu la
  tinta i el paper canviats. Cada línia es retalla amb `...` a la seva columna, i el detall va a la dreta amb
  l'amplada que li queda, o sigui que el nom i la mida no es trepitgen mai.

```lua
local bar = ui.progress(300, 28)
bar.value = 50
bar:place(20, 60)

local s = ui.slider(300, 56)
s.value = 30
s.suffix = '%'
s.step = 5
s.scale = 3
s:place(20, 110)
s.on_change = function(self, value) console.print('slider ' .. value) end

local row = ui.row(300, 64)
row.title = 'Res'
row.detail = '1 033 B'
row.subtitle = 'the sample files of the disk'
row.separator = true
row.marked = true
row:place(20, 190)
ui.present()
```

Una barra a mig fer, un slider que el dial mou i quatre files de llista amb la tercera marcada són els tres
controls alhora. Les proves que mesuren la conseqüència són `test_a_progress_bar_fills_a_prefix_of_its_track`,
`test_a_slider_puts_the_knob_where_the_value_says` i
`test_a_row_puts_its_detail_on_the_right_and_inverts_when_it_is_marked` a `test_ui`, i
`test_the_dial_moves_the_value_of_a_slider` a `test_apps` (docs/80).

### `ui.panel`: la pàgina és una declaració (0.70.0)

**Un panel és un lloc, no un dibuix**: no té buffer, no ocupa cap píxel, i l'únic que fa és donar a cada fill el
seu marc. Tres fluxos: `'vertical'` (una columna: cada fill sota l'anterior, amb el `gap` al mig), `'horizontal'`
(una fila: cada fill a la dreta de l'anterior) i `'overlay'` (tots al mateix punt, l'últim afegit davant).

- **El `padding` és de dins del panel** i el `gap` és el que hi ha entre dos fills; cap dels dos és una constant del
  sistema, perquè una pàgina de quatre línies i una de dues no volen el mateix aire.
- **Un fill és tan gran com el que va demanar** (`ui.label(200, 20)`), i **creuat al flux** és tan gran com el panel:
  una línia d'una columna és tan ampla com la columna. Això és el que fa que l'app no hagi de dir cap coordenada.
- **`child.share` és un percentatge del box** (0.103.0): `1` a `100`, i és **de dins del box** i no del que sobra,
  o sigui que una cel·la que diu `50` és la meitat del panel tant si els germans són fixos, amb pes o no hi són. És
  la manera de dir un VBox de dues meitats o un HBox de 25/75 sense comptar el que han demanat els altres.
- **`child.weight` parteix el lloc que sobra**: les cel·les amb pes 0 es queden la mida que tenen, les que tenen
  `share` ja s'han endut el seu tros, i el que queda es reparteix pel pes amb **el darrer que pren el romanent** (o cent
  píxels d'arrodoniment deixarien una tira de pàgina al fons del panel). Un pes de 0 a 15.
- **Tres maneres de col·locar-se, i cada cel·la tria la seva**: `share` (el percentatge), `weight` (el que sobra) o
  cap dels dos (la mida amb què es va fer). No cal dir-ho a totes: una cel·la fixa conviu amb una de percentatge i
  amb una de pes.
- **Quan es fa el repartiment?** Quan el panel es dibuixa. Per això una pàgina girada, una vista d'una altra mida o
  un fill afegit de nou es col·loquen sols: l'app no ha de tornar a calcular res.
- **El fill que no és del panel no es toca**: si un control s'ha mogut a un altre lloc, el panel el salta, o deixaria
  un forat on no hi ha ningú.

```lua
local page = ui.panel(300, 400, 'vertical')
page:place(20, 60)
page.padding = 12
page.gap = 8

local title = ui.label(10, 40)
title.text = 'Alarms'
title.scale = 3
page:add(title)

local body = ui.label(10, 100)
body.text = 'Nothing to wake up for'
body.weight = 1          -- es queda el lloc que sobra
page:add(body)

-- **I una cel·la que vol el 40 % del box**, sigui quina sigui la mida de les altres:
local half = ui.panel(10, 10, 'vertical')
half.share = 40
page:add(half)
ui.present()
```

### `ui.tabs` i `ui.dots`: on ets a la pàgina (0.70.0)

- **`ui.tabs`**: `items` és un array de paraules (vuit com a molt) i `index` és quina està triada, 1 a n; **0 vol dir
  cap**. **Una tira alta té més d'una fila** (0.189.106, l'amo: *«El control de pestanyes haurà de poder treballar amb
  varies files de pestanyes»*): les files són les que hi caben amb **un terra de 52 píxels per fila** —el terra d'un dit,
  el mateix que el d'una fila de menú— i les pestanyes es reparteixen en columnes, o sigui que 156 píxels donen tres files
  de tres cel·les de 172 i una pàgina d'ajustos pot tenir set o vuit pestanyes en una tira. **La cel·la és la que decideix
  el dit i el dial**: el dibuix, la parada del dial i la caixa que pren un toc surten de la mateixa graella, i una
  pestanya de la segona fila respon on el vidre l'ha pintada (el que faltava, trobat amb el panell d'ajustos a la mà). Les columnes són iguals, i **la triada és la que no té la línia a sota**: a dos tons no hi ha negreta ni
  color, i treure la línia és el que diu «ets aquí» (el que el vell va aprendre a `tab_strip.h:44`). **Cada pestanya
  és una parada del dial** (0.99.0, com al projecte del paper, on les pestanyes són botons): les fletxes entren a la
  tira i van d'una pestanya a la següent, i surten de la tira per qualsevol dels dos caps; **el centre tria la
  pestanya on és el cercle**, i llavors l'app ho sap per `on_change(self, index)`. **La pestanya del cercle es pinta
  invertida** —la cara pren la tinta i la paraula el paper, i la línia i el marc del darrere van a l'inrevés—, que és
  el mateix senyal que fa servir qualsevol control enfocat. `focus_index` diu quina és (1 a n, 0 = el cercle és en
  un altre control) i una app pot llegir-lo.
- **`ui.dots`**: `pages` i `current`, i el de la pàgina on ets **és una bola plena i més gran**, mentre que els altres
  són **anelles amb paper a dins**, tots enfilats en un **pal** que només es veu a l'aire entre dues boles (0.94.1). Són
  dos tons i prou —negre i paper—, i per això la tira es pot pintar i esborrar amb la forma d'ona binària; una tira de
  grisos s'hi va quedar esborronada al projecte vell. **Amb una sola pàgina no dibuixa cap bola** —un punt sol no diu res i
  costaria un repintat del panell per dir-ho— **però sí que pinta el seu paper** (0.176.0): és un control i el seu requadre
  s'ha de cobrir, perquè un control que no pinta res no esborra el que hi havia (el lector d'un capítol d'una sola pàgina
  hi trobava les boles del capítol anterior, docs/90). El lloc de cada bola és el de la més gran, o la tira es mouria de
  costat quan la gran canvia de punta. **Si les pàgines no hi caben**, la tira en dibuixa tantes com hi caben i la finestra
  d'elles que conté la pàgina on ets: el comptador no surt mai de la seva caixa i la pàgina que llegeixes és sempre una
  de les boles. **I als caps on la finestra no arriba a les pàgines de debò, la tanca amb tres boles que es fan més
  petites** (0.139.0): **16, 12 i 8** píxels al costat de la bola de 25 —2/3, 1/2 i 1/3 d'ella—, amb **8** d'aire entre
  dues i **16** de separació de la tira, que és el dibuix del paginador del paper (la seva tira del peu escriu 8, 6 i 4
  al costat d'una bola de 12, i les proporcions són les mateixes; aquella bola de 12 era del projecte del qual es va
  portar el dibuix, i no la tira que dibuixava el lector d'aquest arbre, que és un `ui.dots` des de la 0.176.0).
  Aquestes marques són el que diu que hi ha moltes més pàgines de les que es poden dibuixar; una finestra que només
  llisca no ho diu a ningú. Una caixa massa estreta per a
  les tres marques (a 37 píxels d'alçada en vol 68 a cada cap) es queda amb la finestra de sempre, sense marques.
  **El nombre de pàgines va d'1 a 512** (0.138.0): era un byte amb un topall de 32, que és menys que les
  pàgines d'un capítol de debò.

  **Les mides són les del projecte del paper, exactes** (0.112.0): bola de **19** píxels per a les pàgines que no són
  obertes, amb una anella de **2** píxels de tinta i paper a dins; bola de **25** per a la que es llegeix, **sòlida**, i
  és l'amplada de **totes** les caselles; **7** píxels d'aire entre dues boles i un **pal de 3** que les enfila. La caixa
  que demana el disseny és de **37** píxels —la bola gran i **12** d'aire a sota, perquè la tira no s'enganxi a la vora—
  i la tira es pinta **a dalt de la seva caixa**, amb el que queda per sota. Una caixa més baixa que 37 encongeix tota la
  tira amb el mateix factor (l'aspecte no canvia); una de més alta li deixa l'aire a sota. **L'amplada sí que és la de
  la pàgina**: la tira es centra dins del que li donen i es talla al marc, o sigui que una app ha de donar-li l'amplada
  on vol que es vegi (a les apps del disc: `ui.dots(view.width - 2 * 12, 37)`).

  **I el paginador és el mateix a tot arreu, que és el que el fa entendre** (0.176.0). La caixa del disseny i la tinta
  del control no són una recomanació per a qui el fa servir: **el peu d'una llista i el d'una graella demanen aquesta
  caixa de 37 i la tinta del control** (`color`/`text`, negre) i no el `dim` d'una paraula secundària. Abans no era
  així —una llista donava a la tira un terç de la fila, amb un terra de 24 i un sostre de 37 (o sigui una bola de 20 a 33
  segons la fila), una graella una banda de 28 (bola de 24) i un `ui.dots` una bola de 25, i la de la graella anava en
  gris—, i l'amo ho va veure de seguida: *«per qué és tant gris el paginador? no és un UIControl? per qué cada cop
  que n'uses un és diferent? … el paginador ha de ser igual a tot arreu, si no no s'entén que és un control
  paginador»*. **Un sol dibuix, una sola mida, una sola tinta**; una app que li doni una caixa més baixa és l'única que
  el fa petit, i ho fa a posta (docs/92 §27).
- Cap dels dos no és un dibuix de l'app: són controls del nucli, com la resta (docs/92 §10).

### `ui.focus`: on és el dial quan la pàgina es torna a construir (0.97.4)

**Una pàgina que es construeix de nou perd el control on era el dial**, i la volta comença
al primer control de l'arbre, que en una app amb una tira de pestanyes és la primera pestanya.
Fins a 0.99.0 això era una trampa: la tira era **una sola** parada, les fletxes la recorrien
canviant la pestanya, la pàgina es tornava a construir a cada moviment i la volta tornava a
començar a la tira. Amb la placa a la mà, l'amo ho va dir el 7/11: *«no puc pitjar res, i els
botons físics només em mouen per les pestanyes»*. **Aquella trampa ja no hi és** —cada pestanya
és una parada i les fletxes no trien res—, però una pàgina que es torna a construir per un altre
motiu (un botó que la canvia, una dada que arriba) continua perdent el dial, i per això hi ha la
crida.

`ui.focus(control)` diu on ha d'anar el dial:

```lua
local first = nil
local function keep(control)
  if first == nil and control.focusable == true then first = control end
  return control
end
-- ... es construeix la pàgina ...
if first ~= nil then ui.focus(first) end
```

**I el cercle surt al vidre de seguida**, sense esperar el `present` de la pàgina: aquesta
crida es fa just després de construir, i un cercle que no es veu no és cap resposta.

**I la pàgina s'esborra abans de construir-la** (`ui.clear(15)`): un control pinta el seu
rectangle i no més, o sigui que una pàgina de tres controls darrere d'una de sis deixa els
tres de l'abans al vidre.

### Una parada per pestanya: la tira com la del projecte del paper (0.99.0)

**A la tira, el dial no tria: camina.** Cada pestanya és una parada pròpia —el projecte del
paper fa que les pestanyes siguin `Button` i que el navegador les recorri d'una en una
(`tab_strip.h`: *«The tabs ARE `Button`s and the strip hands them to the navigator as
focusable»*)—, i el centre és qui tria la pestanya on és el cercle:

- les **fletxes** entren a la tira, van d'una pestanya a la següent i **surten** per qualsevol
  dels dos caps cap a la pàgina de sota, o sigui que la tira ja no s'empassa cap tecla;
- el **centre** posa `index` a la pestanya del cercle i l'app ho sent a `on_change(self, index)`;
- la **pestanya del cercle es pinta invertida** (la cara pren la tinta, la paraula el paper i
  la línia i el marc van a l'inrevés), que és el mateix senyal que fa servir un botó enfocat;
- `focus_index` diu quina pestanya té el cercle (1 a n, i 0 quan el cercle és en un altre
  control), i una app pot llegir-lo.

**La prova del vidre** és a l'emulador: dues proves noves —una parada per pestanya, i la inversió
llegida píxel a píxel de la superfície— i totes dues es posen vermelles quan se'ls treu la línia
que proven.

### Quants controls hi caben: els que la memòria deixi (0.102.0)

**No hi ha cap número de controls.** La taula de controls la pren el nucli de la **memòria extra** (la PSRAM de la
Paper) quan arrenca, i `ui::canvas_count()` diu quants n'hi ha: mig megabyte de taula són **2 978 controls** de 176
bytes cada un (mesurat al registre, `[I][UI] the table of canvases: 2978 slots of 176 bytes`, i el que sobra de PSRAM
queda per als buffers, que és el que de debò costa (una vista de 540 × 892 són 241 KB). Si el bloc no hi cap, la mida
es parteix per dos fins que hi càpiga, o sigui que una placa amb poca memòria extra en té menys i no es queda sense
pantalla. **`allocate` cau a la RAM del xip quan no hi ha memòria extra**, i això és el que fa que en una placa sense
PSRAM la taula mengi RAM interna abans que cap app corri: és el risc pendent que explica
[`75`](75-pressupost-de-memoria.md) §«La taula de canvas i la RAM interna».

**Un control no té cap sostre de fills**: la llista de fills és enllaçada (el primer i el següent), i un panel de
quaranta files es col·loca sencer. Abans hi havia `kMaxControls = 32` escrit al capçal, i era **tres** coses alhora:
quants controls cabien, quants fills podia tenir un control, i —al pont— quantes parades podia recórrer el dial. Les
tres són ara la mateixa: la memòria.

**I una vista amb buffer tampoc** (`0.174.5`): fins llavors hi havia **vuit** controls amb buffer alhora —la vista de
l'app inclosa—, escrits al capçal com `kMaxCanvases`, i era l'últim número d'aquell fitxer que la memòria no podia
dir. El launcher d'onze apps en demanava onze de 72 × 72 i la vuitena tornava `nil, E_NOMEM`, o sigui que **quatre
caselles de la graella es quedaven sense icona** i la pàgina no en deia res (trobat per l'amo, 10/11). Ara el que no
hi cap ho diu l'assignador, i una app que rep `nil` té el motiu a la segona tornada: `local box, why = ui.canvas(w, h)`
(docs/75, docs/90).

### Què pot contenir què: el control que anida (0.101.0)

**Un control que conté un altre control és un canvas amb fills.** Tots els controls són el mateix objecte —una vista o
una caixa amb un lloc dins del pare— i el dibuix fa el pare i **després** els fills, retallats al marc del pare. Per
això `pare:add(fill)` existeix a tot arreu; el que canvia és **si el pare pinta el seu contingut ell mateix**.

| Control | Fill | Per què |
|---|---|---|
| `ui.root()` / `ui.canvas()` | **sí** | la vista de l'app |
| `panel` | **sí, i col·loca** | `flow` vertical/horitzontal/overlay, `padding`, `gap` i `weight`: és l'únic que reparteix l'espai |
| `button` | **sí** | el fill es compon sobre la cara; **la cara invertida arriba al fill** (vegeu abaix) |
| `checkbox` | **sí** | la caixa a l'esquerra; de `cb:box()` cap a la dreta el marc és de l'app |
| `label` | **no** | és una línia de text i el pintor omple tot el marc → `E_INVAL` |
| `dots` | **no** | són les boles de la pàgina i no hi ha cap lloc per a res més → `E_INVAL` |
| `tabs`, `list`, `menu`, `menu_bar`, `month`, `icon_grid`, `notification_bar`, `selector`, `dialog` | **encara no** | els seus elements són **camps** (paraules i números): no hi ha ni un lloc per fill per element ni geometria per element, i el pintor dibuixa ell mateix el mot |
| `row`, `progress`, `slider`, `sparkline`, `pie`, `textbox`, `textbox_multiline` | tècnicament sí | però el pare pinta tot el marc i el fill hi queda a sobre: no és un contenidor útil |

**La cara invertida arriba als fills.** Un botó amb el cercle (o amb el dit a sobre) pinta la cara de tinta; el que
porta a dins es dibuixa **sobre tinta** i intercanvia els seus dos tons, o sigui que una etiqueta dins d'un botó
enfocat és **paper sobre tinta** i no un forat blanc dins d'una caixa negra. Ho fan `label`, `row`, `checkbox`,
`sparkline` i `pie`; un `panel` no pinta res i només passa el testimoni. **No ho fa una imatge**, perquè una imatge
no és un control sinó una crida (`ui.image`).

**I el control que es gira ho diu ell mateix** (0.106.0): el que passa als fills no és una llista de noms dins del
dibuix, sinó una propietat del control (`button`, `checkbox`, `row` i les entrades de llista i de graella la porten).
Un control que pinta la seva pròpia cara de tinta quan té el cercle, el dit o la marca **dirigeix els seus fills a
l'altra cara**; si ja està sobre tinta, l'intercanvi el torna a paper, que és el mateix d'un nivell més avall. Abans
d'aquesta regla la llista era dins del dibuix i només tenia el botó i la casella, i per això una **entrada marcada
deixava les seves etiquetes sobre paper**: un pegat blanc damunt la tinta de la fila.

```lua
local b = ui.button(400, 80)
local words = ui.label(360, 44)      -- el pintor del botó no el toca: el dibuixa l'etiqueta
words.text = 'inside'
b:add(words)
```

La inversió **no és un estat del sistema**: viatja com a argument del dibuix (`draw(self, depth, inverted)`), perquè
un dibuix que falla i surt de l'intèrpret deixaria un flag encès i la resta de la pàgina sortiria girada (docs/92 §15).

**I un fill que no sap dibuixar-se sol no es gira** (0.178.0): un `ui.canvas` sense `on_draw` compon els mateixos píxels
que té, i per això la icona del llançador quedava com un **quadrat blanc** damunt del bloc negre de la cel·la. El que ho
arregla és el que el projecte vell feia amb una sola crida sobre la cel·la triada (`invertRoundRect`): el canvas de la
imatge té un `on_draw` que la torna a pintar i, quan el segon argument diu que és sobre tinta, **gira la caixa sencera**
amb `cv:invert(0, 0, w, h)` — el paper de la icona es torna el negre de la cel·la i els grisos del dibuix es queden,
que és el que fa que la icona sembli no tenir caixa.

### Els estats d'un control: seleccionat, premut i deshabilitat (0.100.0)

Un control no és una foto: té estats, i cada estat es veu al vidre i diu què pot passar si el prems.

| Estat | Camp | Com es veu | Què respon |
|---|---|---|---|
| **Normal** | — | el dibuix de sempre | tot |
| **Seleccionat** (té el dial) | `focused` | invertit o amb anella, segons el control, **i només mentre es fan servir les tecles** (0.179.7) | el centre, i les fletxes si té valor |
| **Premut** | `pressed` | la cara baixa quatre píxels i la vora es canvia | res mentre dura: és el moment |
| **Deshabilitat** | `disabled` | la seva tinta baixa al `dim` del control (8 per defecte) | **res**: ni el dial, ni el dit, ni el teclat |

**`disabled = true` és l'estat que diu «ara no».** El control continua a la pàgina i es dibuixa —una persona ha de
poder llegir què no està disponible—, però **la tinta cau al `dim` del propi control** (la mateixa que ja fa servir
una paraula secundària) i el paper no es toca: el fons, i la pista d'un slider, queden com eren. Es pinta **sense
l'anella**, perquè no pot tenir el focus.

**I no rep res**: `ui_target_is_focusable` el refusa, i és la pregunta que fan els tres camins d'entrada —la volta del
dial, el dit i el teclat (que només s'obre en un quadre que la volta li ha donat)—. O sigui que un control apagat no
es pot enfocar, ni prémer amb el dit, ni escriure-hi.

**L'estat baixa als fills**, com a qualsevol sistema: apagar un botó apaga l'etiqueta que porta a dins, i tornar-lo a
encendre la torna. I **baixa igual si el fill arriba després** (0.106.0): un control afegit a un pare apagat **neix
apagat**, perquè sinó el pare es va apagar quan el fill encara no hi era i la pàgina quedava amb un forat per on el
dial hi entrava.

**Un fill que l'app ha apagat pel seu compte no el torna a encendre el pare** (0.106.0): el sistema guarda de qui ve
cada `disabled` (`__off_father`), o sigui que tornar a encendre un panell retorna els fills que ell va apagar i deixa
apagats els que l'app va decidir. Abans, encendre el pare encenia tot el que hi havia a dins i es menjava la decisió de
l'app.

```lua
local save = ui.button(300, kButton)
save.disabled = true          -- es dibuixa fluix i no respon a res
-- ... arriba la connexió ...
save.disabled = false         -- torna el dibuix de sempre i la volta hi pot caure
```

**Escriure `disabled` repinta el control** (i els seus fills), i si el control tenia el dial, el torna: deixar
l'anella sobre un control que cap tecla no pot tocar és una pàgina que menteix sobre on caurà una pulsació.

### Qui té el focus: `focusable` és de cada control (0.106.0)

**Només un control té el focus, i els fills no el tenen: el dibuixen.** Un botó amb una etiqueta a dins és **una
parada** del dial —el botó— i l'etiqueta no n'és cap; el que passa és que la cara invertida del botó arriba al fill i
la paraula surt en paper. La confusió de «qui té el focus aquí» es desfà amb una pregunta sola: **qui és al
recorregut**, i això ho diu `focusable`, que és un camp de **tots** els controls.

| Control | `focusable` per defecte | Per què |
|---|---|---|
| `button`, `checkbox`, `slider`, entrades de llista i de graella | `true` | són el que una persona prem o mou |
| `tabs`, `list`, `icon_grid`, `menu`, `menu_bar`, `selector`, `notification_bar`, `month`, `dialog`, `textbox`, `textbox_multiline` | `true` | tenen un valor o una pàgina que les fletxes mouen: el dial hi ha de poder caure |
| `panel`, `row`, `progress`, `sparkline`, `pie`, `dots`, `label`, `ui.canvas`, `ui.control` | `false` | són un dibuix o una cel·la: el control que interessa és el de dins, o cap |

- **`control.focusable = true`** fica qualsevol control al recorregut —una etiqueta, una cel·la d'un `panel`,
  `ui.control(w, h)`—, i **`= false`** en treu un que hi era de sèrie. És el que fa que un botó físic sàpiga a qui pot
  donar el focus: la volta, el dit i el centre pregunten el mateix (`ui_target_is_focusable`), i un control que diu
  `false` no el rep mai de cap de les tres maneres.
- **`focusable = false` no vol dir apagat**: el control es pinta igual i l'app el pot prémer pel seu compte; el que no
  fa és entrar al recorregut del sistema.
- **El valor és `true` o `false` i res més**: un `3` és un error (`a control's focusable is true or false`), perquè és
  l'únic camp que decideix si una persona pot arribar a un control.
- **Un control deshabilitat no és enfocable encara que digui `focusable = true`**: el `disabled` mana. I si perd el
  dial en el moment que s'apaga, el torna, i el primer control enfocable que aparegui el recull.
- **El focus el col·loca l'app amb `ui.focus(control)`** quan una pàgina s'ha tornat a construir, i no fa res si aquell
  control no és al recorregut.

```lua
local b = ui.button(400, 80)
b.focusable = false           -- es pinta, però la volta no s'hi atura
local w = ui.label(400, 44)
w.focusable = true            -- una etiqueta que sí: el centre la prem
```

**Les entrades d'una barra de menú ja tenien el seu `enabled`** des de 0.68.0, amb el mateix dibuix apagat i salts a
la volta; ara és el mateix to i la mateixa regla. **Les opcions d'un menú de targeta no**: allà el que no es pot fer
s'amaga, perquè una targeta és la llista del que es pot fer **ara** (docs/92 §14).

### El selector es veu quan es fan servir les tecles (0.179.7)

**L'anell no és una decoració: diu on caurà la pulsació del centre.** Una persona que llegeix la pàgina amb el dit no
necessita aquest avís —el dit ja diu on és— i l'anell és tinta que s'ha de netejar cada vegada que es toca una altra
cosa. L'amo ho va demanar així: *«Si s'usa el dit el selector del focus ha d'amagar-se. Si es tornen a usar els botons
físics ha de tornar. Per defecte el selector de focus ha d'estar desactivat fins que s'usen els botons»*.

- **De sortida no hi és**: una pàgina que s'acaba d'obrir ensenya els controls amb el dibuix de sempre, sense cap
  anell, encara que el dial ja sigui en un d'ells.
- **La primera tecla el fa sortir** on el dial ja era, i la mateixa tecla fa el que havia de fer: un botó que només diu
  «entra» pinta l'anell abans d'entrar, o sigui que la persona veu on era abans de veure-ho canviar.
- **El primer dit el torna a amagar**, i la pàgina es repinta al mateix torn: el control que el tenia queda sense anell
  encara que no hagi canviat res més de la pàgina.
- **I no es perd res**: `focused` continua volent dir «el dial és aquí» i l'app continua rebent `on_focus` mentre
  l'anell no es veu, i la tecla següent camina **des d'on era** i no des del principi de la pàgina. Un anell amagat no
  és un dial perdut.
- **Cada app comença sense anell**: l'estat viu amb la màquina de l'app, o sigui que obrir-ne una altra és tornar al
  defecte —amagat— i el primer botó d'aquella app el fa sortir. És el que vol dir «per defecte»: el que encara no ha
  vist cap tecla.

### La tecla es pinta sola: el sistema és qui la rep (0.98.0)

**`ui_button_event` pren la tecla abans que l'app en sàpiga res.** La volta del dial i la
baixada d'un botó són canvis de l'arbre, i l'app només pinta quan demana un `ui.present`: una
app que espera dins d'un `sys.delay` no en demana cap, o sigui que el cercle es movia i el
vidre no deia res. Amb la placa a la mà, l'amo ho va llegir com el que és: *«l'app Showcase no
respon a l'usuari»*. Mesurat a l'emulador, la volta ja hi era —tres parades a la pàgina i el centre
rebut— i el vidre no es movia ni un píxel.

Per això **el sistema pinta el que ell ha canviat**, i ho fa pel mateix camí que l'app: dibuixa
el que deu un dibuix, compon l'arbre i demana el pintat. Com que només viatgen les regions que
han canviat, un cercle que es mou costa la caixa del seu control i no la pàgina. És el
`feedback()` del projecte del paper (`src/ui/button.cpp`: *«the pressed state is immediate
feedback: it is what the user is waiting for»*), i passa a quatre llocs: quan el dial es mou,
quan `ui.focus` col·loca el cercle, a la baixada i a la pujada d'un botó, i **quan una tecla mou
un valor** (0.179.11): el cursor d'una graella, la pàgina d'una llista, el número d'un lliscador o
el dia d'un calendari deien que sí a la tecla i el vidre no es movia fins que l'app presentava pel
seu compte, que és una pàgina que sembla morta.

**Què fa una pulsació, en canvi, és de l'app**: el sistema només ensenya que el control ha
rebut la tecla. Una pàgina els controls de la qual no tenen cap `on_click` respon al dial i no
di res quan es prem, i això és una app muda i no un sistema que no respon. L'app de mostra ho
ensenya: cada control que dona al dial escriu què s'ha premut a la línia de baix.

### La pàgina és un anell, i el que no es veu no és una parada (0.156.1)

El recorregut és **circular sobre els controls de la pàgina**: de l'últim de la pàgina es passa al
primer i del primer a l'últim, i per això no hi ha cap tecla que deixi la persona enlloc —ni al
principi ni al final de la pàgina, que és el que faria una volta que s'aturés als extrems—.
**La llista de parades és la de la pàgina i no la de l'arbre**: un control el marc del qual cau
fora del pare no hi és, i per això el cercle no pot marxar a una cosa que no es veu. **L'excepció és
la cel·la d'una graella** (0.157.0): les cel·les d'una `ui.icon_grid` són parades encara que siguin
d'una altra pàgina del control, perquè **la pàgina ha de poder seguir el cercle** —la cel·la on cau
el dial la col·loca la graella quan el seu `index` es mou—. Sense això, una pàgina amb més cel·les que
les que hi caben no es podia recórrer mai més enllà de la primera.

**I el final d'una pàgina no és el final del camí** (0.179.4): les files d'una llista de les altres
pàgines també són fora del marc, però **una passa més enllà de l'última fila visible gira la pàgina** i el
cercle va a la primera de la nova —i una passa enrere de la primera gira a la pàgina anterior amb el
cercle a l'última fila seva—. És la mateixa promesa de la graella dita per a les files, i és el que fa
que una llista de més files de les que hi caben es pugui recórrer amb les tecles i no només amb el dit. A
l'última pàgina la tecla torna al recorregut i surt de la llista, que és l'anell de la pàgina i no un
cul-de-sac (docs/90).

**Una graella amb les cel·les de l'app a dins és una caixa i no una parada** (0.156.1, i és un
arranjament demanat amb les paraules de l'amo: *«sembla que et pots sortir per l'esquerra i per la
dreta amb el focus»*). Les parades són les cel·les que porta, i la graella com a parada pròpia era
un fantasma on el cercle podia caure —el cercle era tota la caixa de la graella, que el control no
pinta, o sigui que semblava que el focus hagués marxat de la pàgina— i des d'allí la volta seguia
l'ordre de l'arbre i no el de la pàgina. Una graella amb els `items` de la pròpia control **sí** que
és una parada: allà les cel·les són del control i `index` les camina.

**Les pàgines d'una graella són de la graella, i el seu peu és el paginador** (0.157.0, i el paginador des de la
0.175.0): `ui.icon_grid` deixa fora del marc les cel·les de les altres pàgines i **pinta el peu amb el paginador del
sistema** —el mateix dibuix de `ui.dots` i del peu d'una llista, els punts enfilats en una vareta amb la pàgina que es
llegeix més gran—, o sigui que **una app no ha de fer cap paginador**: la graella compta les seves cel·les, sap a quina
pàgina és cadascuna i la resta és seva. El que abans era una banda de dos botons i un número escrits per l'app (0.154.1)
l'amo el va fer treure: *«usa sempre els UIControls que hi hagin abans de fer-ne un de nou»* (8/11). Fins a la 0.175.0 el peu eren les paraules `N / M` i dues marques que volien semblar
fletxes —un tercer paginador dibuixat a mà dins d'aquest fitxer— i l'amo les va fer fora: *«que es 1 / 2 que hi ha sota el
grid? usa el paginador Dots … no inventis controls o dibuixs controls falsos»*.

**I la pàgina es passa amb el dit, d'esquerra a dreta o de dreta a esquerra** (0.175.0): un dit que camina de costat
sobre la graella —quaranta píxels o més, el doble del llindar d'un toc— la passa a la pàgina següent si va cap a
l'esquerra i a l'anterior si va cap a la dreta, i **el cercle va a la primera cel·la de la pàgina nova**, que és el que
fa que la pàgina el segueixi. El gest és d'**una pàgina per contacte** i no és mai una premuda: la cel·la on s'aixeca el
dit no es tria. Una graella que és a l'última pàgina no fa res si el dit hi va cap a l'esquerra —no dona la volta—, i una
app no ha de registrar cap gest: és el control i prou (docs/30, docs/90).

**I el cursor l'escriu el sistema** (0.179.4): la pàgina d'una graella és la del seu `index`, i fins a la 0.179.3 cada
llançador havia d'escriure aquell número a l'`on_focus` de **cada** cel·la —una línia per cel·la, i l'app que se
n'oblida té una pàgina que no gira mai—. El cercle és del sistema i el focus arriba en un sol lloc, o sigui que `index`
es posa allà, abans que es pinti el cercle: una cel·la d'una altra pàgina que pren el cercle és una pàgina que la
graella torna a col·locar, i el seu peu diu on ets sense preguntar-ho a l'app. Una graella amb els `items` del propi
control no té cel·les a qui seguir: allà `index` és el cursor i el mouen les fletxes (docs/30, docs/90).

### `ui.list` amb entrades: files que són controls (0.104.0)

**Una llista de dades és el camí curt i una llista d'entrades és el complet.** Fins a 0.103.0 una llista només podia
ensenyar el que cap en tres camps —`title`, `detail`, `subtitle`—; ara la fila pot ser **un control de l'app**:

```lua
local list = ui.list(420, 180)
list.row_height = 56
local entry = ui.list_entry(420, 56)     -- la fila: paper, separador, marca i focus
local words = ui.label(300, 44)          -- el que hi hagi dins és de l'app
words.text = 'row 1'
words:place(12, 6)
entry:add(words)
list:add(entry)                          -- i la llista la col·loca
```

- **`ui.list_entry(w, h)`** és la fila: pinta el paper —o la tinta quan és la `marked` o la que té el cercle— i la
  **línia del separador**, i **no pinta cap paraula**. El contingut és el que l'app hi posa: una etiqueta, una fila de
  dues cel·les (`ui.panel(…, 'horizontal')`), una caixa amb una imatge i un nom.
- **La llista col·loca les entrades de la pàgina on és**: `row_height` mana, i el peu de les pàgines es reserva sol. Les
  entrades de les altres pàgines es posen **fora del marc**, on el retall no les compon i el dial no hi arriba.
- **Les fletxes giren les pàgines** igual que amb dades, i l'app ho sent a `on_page(self, page)`. El nombre de files és
  el de fills quan no hi ha `items`.
- **I el dit també, i la pàgina és la de la llista i no la de l'app** (0.179.4): un gest de costat passa la pàgina i una
  passa més enllà de l'última fila visible també, amb el cercle posat a la primera fila de la pàgina nova. **L'app no ha
  de llegir cap gest ni escriure cap pàgina**: fins a la 0.179.3 l'`about` tenia un `touch.gesture()` i un `kSlidePx`
  seus per fer girar aquesta llista, i eren un paginador a mig fer dins d'una app (docs/30, docs/90).
- **El gest és de la llista on el dit va caure, i el peu és al fons de la caixa** (0.183.2, l'amo amb la llista de les
  cares a la mà: *«la llista no pagina i al acabar el gest, l'item sota el dit queda seleccionat»*, i *«el paginador ha
  d'estar el mes avall possible del control»*). Tres coses del sistema, no de l'app:
  - **la pàgina que gira és la de la llista on va començar el contacte** i no la del control que hi ha sota el dit en la
    fila que ja ha caminat prou —una mà que surt de la fila que havia tocat és el cas normal d'un swipe—, que és la
    regla que la barra i la pàgina ja seguien: *«l'event l'ha de rebre l'objecte que hi ha sota quan comença l'acció»*;
  - **un gest no acaba mai en un toc**: un contacte que ha caminat no clica en aixecar-se, i el contacte que arriba
    **fins a cent cinquanta mil·lisegons** després d'un gest tampoc —és el mateix dit o un panell que ha partit el
    contacte en dos, i el toc que cau al mig és el que triava la fila i no la pàgina—;
  - **i el contacte viu el que viu el vidre**: la finestra de silenci que el nucli espera abans de donar el dit per
    aixecat és **de tres escaneigs del xip que hi ha** (mai menys de trenta mil·lisegons), i l'aixecament el diu el
    panell mateix quan lliura un frame sense punts, en comptes d'endevinar-lo amb un rellotge (docs/50).
- **Una premuda és del control que va rebre el dit, i es deixa anar quan el dit el deixa** (0.183.3). Una fila es prem
  en baixar i es desprèn **en sortir-ne el dit**, no en aixecar-lo sobre una altra fila: l'aixecament anava al control
  que hi havia sota el dit en aquell moment, i la fila on el gest havia començat **es quedava premuda al vidre** —la
  fila fosca sota el dit després d'un swipe—. El cost no canvia: seixanta-quatre píxels de fila, i no el full. I si el
  dit deixa el control perquè la pàgina es reconstrueix, l'aixecament els deixa anar tots abans de tancar el contacte.
- **`items` i les entrades conviuen**: si la llista té fills, es col·loquen ells i el control només pinta el fons i el
  peu; si no en té, es pinten les files de dades com sempre. Una llista no s'ha de migrar per començar a fer servir
  entrades.
- **Cada entrada és una parada del dial** (és un fill, i el recorregut baixa per l'arbre), o sigui que una llista de
  sis files té sis parades a més de la pròpia llista (que és la que gira les pàgines).

### `ui.icon_grid` amb entrades: cel·les que són controls (0.105.0)

**La graella és una pàgina amb una reixa, i les cel·les eren dades.** Fins a 0.104.0 una cel·la només podia ser una
paraula curta (`mark`) i una de llarga (`label`); ara la cel·la pot ser **un control de l'app**, i és el que demana un
launcher de debò: una imatge amb el seu nom, una caixa de dues cel·les, una miniatura:

```lua
local grid = ui.icon_grid(500, 400)
grid.columns = 4
grid.scale = 2
local cell = ui.grid_entry(100, 100)      -- la cel·la: paper i focus
local box = ui.label(80, 40)              -- el que hi hagi dins és de l'app
box.text = 'A'
box:place(10, 10)
cell:add(box)
grid:add(cell)                            -- i la graella la col·loca
```

- **`ui.grid_entry(w, h)`** és la cel·la: el mateix control que `ui.list_entry` —paper, tinta, `marked` i el cercle— i
  **sense la línia del separador**, perquè una reixa no té files separades. **No pinta cap paraula**: el contingut és
  el que l'app hi posa.
- **Qui diu on va cada cel·la és el nucli**, amb la mateixa aritmètica que el pintat i el dit: la graella en dona la
  caixa a l'app (`icon_grid_cell`, per dins del pont) i el pont hi posa el control amb `canvas_resize` i
  `canvas_place`. Una cel·la d'una pàgina on la graella no és **no té caixa**, i el pont la posa fora del marc, allà
  on el retall no la compon i el dial no hi arriba.
- **`items` i les entrades conviuen**, com a la llista: si la graella té fills, la cel·la és el fill i el control
  només pinta **el paper de la pàgina i el peu**; si no en té, es pinten les cel·les de dades com sempre. **El nombre
  de cel·les d'una graella d'entrades és el de fills**, i amb ell es compten les pàgines que diu el peu.
- **Les fletxes caminen les cel·les i la pàgina segueix el cursor**, igual que amb dades: no hi ha res a fer a l'app —ni
  tan sols posar `index`, que el sistema escriu on arriba el cercle (0.179.4)— a part de sentir-ho a `on_page(self, page)`
  si li convé.
- **Cada cel·la és una parada del dial** pel fet de ser un fill, com les entrades de la llista.

### `ui.list`: files en pàgines, i mai scroll (0.71.0)
**A la tinta no es fa scroll**: un scroll és un centenar de pintats petits i una pàgina és un de sol. Per això una
llista **pagina**, i el peu diu en quina pàgina ets.

- **`items` és una taula de taules** (`{title=..., detail=..., subtitle=...}`) o **de cadenes**, que són el títol.
  Les files es pinten amb el mateix pintor que `ui.row` —un sol pintor, o la llista i la fila divergiran— i la
  fila `marked` s'inverteix.
- **Quantes files hi caben i quantes pàgines surten és una sola aritmètica**, i la pregunta la contesta el nucli: el
  peu només existeix si hi ha més d'una pàgina i, quan hi és, es queda la seva banda i les files es compten **de nou**
  en el que queda. Una llista que digués «2 / 4» sobre les files de la cinquena pàgina seria una llista que menteix.
- **El peu és el paginador del sistema i va sota l'última fila** (0.174.2, l'amo: *«a la part d'abaix has posat un
  pager? perqué ocupa tant espai i es veu tant petit? aquest paginador es del sistema?»*). Sí que ho és, i ara ho és
  del tot: el peu d'una llista i `ui.dots` són **un sol dibuix** —les boles del projecte del paper, el pal que les
  enfila, la bola de la pàgina que es llegeix plena i més gran, les altres d'anella i les tres boles que s'encongiran
  quan les pàgines no hi caben— **amb la mateixa bola del disseny a tots dos** (0.176.0: abans la llista l'escalava a la
  banda i el mateix control sortia de 20 píxels en una llista de files curtes, de 24 sota una graella i de 25 dins d'un
  `ui.dots`), i no quatre punts de quatre píxels que eren una segona còpia de la mateixa idea i la petita. **La banda ja
  no depèn de la fila**: són els 37 de la caixa del disseny més les 4 de la línia que tanca les files. **I el peu va al fons
  de la caixa, el més avall que pot estar** (0.183.2, l'amo: *«el paginador ha d'estar el mes avall possible del control
  per deixar el màxim d'espai a les entrades de la llista»*): la 0.174.2 el pintava **on s'acabava l'última fila** —l'aire
  quedava entre les files i el peu, que es llegia com un peu que ocupa mitja pàgina— i la 0.183.2 el torna a posar a la vora
  de baix, que és on s'acaba una pàgina. Quan la caixa és tan estreta que la tira no hi cap, el control pinta el número
  (`2 / 4`) i prou (docs/30, docs/92).
- **`marked` és una fila de tota la llista** i el control en pinta una pàgina: una fila d'una altra pàgina no és la
  triada d'aquesta, i el control ho sap (zero).
- **Les fletxes del dial canvien la pàgina** mentre la llista té el focus i l'app ho sap per `on_page(self, page)`.
  El peu només ensenya el galó del costat on hi ha alguna cosa, i al final del recorregut la tecla torna al dial.
- **I el dit la canvia igual** (0.179.4): un gest de quaranta píxels passa a la pàgina anterior cap a l'esquerra i a la
  següent cap a la dreta (0.188.6: el dit arrossega la pàgina, i fins aleshores era al revés). **Només els costats** (0.188.5, l'amo: *«per passar pàgina vull dreta/esquerra no
  amunt/avall… recorda que la pantalla està girada, el touch està llegint verticals on són horizontals»*): el gest
  vertical (0.179.51) s'ha tret, perquè amb la pantalla girada era el que s'emportava el gest del costat. Fins a quaranta
  píxels d'arrossegament es perdonen, i passat aquest marge el dit anava de debò amunt o avall i no demana res. És **una
  pàgina per contacte i mai una premuda** —la fila on s'aixeca el dit no es tria—, i una llista que és a l'última pàgina no fa res si
  el dit hi va cap a l'esquerra: no dona la volta. És el mateix gest de la graella i el mateix avís per `on_page`, o sigui
  que **una app no ha de llegir cap gest per girar una pàgina**: el paginador és del control i el control el gira ell
  (docs/30, docs/90).
- **El gest comença al control i acaba on vulgui** (0.179.51): el que fa que un control rebi un gest és **on cau el dit**,
  i això val per al paginador igual que per a un botó —un lliscament que comença en una fila de la llista la gira encara
  que el dit s'acabi fora del control i fora de la llista—. Les zones que no són de cap fila (el peu amb les boles, els
  marges de la caixa) no són parada de res i un dit que hi cau no gira la pàgina: el gest s'ha de començar **sobre una
  fila**.
- **La pàgina no es queda mai enrere del cercle** (0.179.4): les files de les altres pàgines són fora del marc i no són
  parades, o sigui que una passa més enllà de l'última fila visible **és la pàgina** —i el cercle va a la primera de la
  nova—, i una passa enrere de la primera gira a l'anterior amb el cercle a l'última. A l'última pàgina la tecla torna
  al dial i surt de la llista.
- **No hi ha cap `visible` i cap control amagat**: la llista no té fills, sinó una taula de dades. Una llista feta de
  controls `ui.row` és possible, però llavors les files que no toquen es dibuixarien igualment i el que s'hauria de
  fer és una altra cosa (docs/90).
- **Una llista que ha d'omplir la pàgina es posa amb `weight = 1`** (0.174.3): el panel reparteix el lloc que sobra i la
  caixa de la llista arriba al marge de baix, o sigui que **hi caben més files i es passa de pàgina menys sovint**. Una
  altura mesurada a mà —`view.height` menys les línies del capçal i unes files de marge— és una endevinalla que deixa
  paper a sota, i una llista amb més lloc que files deixa aquell paper **dins** de la seva caixa: el que el panell dona
  amb `weight` és l'única altura que no s'equivoca (docs/30, docs/90).

```lua
local l = ui.list(view.width - 32, 360)
l:place(16, 120)
l.row_height = 56
l.separator = true
l.items = {
  { title = 'Res',  detail = '1 033 B', subtitle = 'the sample files' },
  { title = 'Apps', detail = '48',      subtitle = 'the apps of this build' },
  { title = 'Data', detail = '4 096 B', subtitle = 'what the apps wrote' },
}
l.marked = 2
l.on_page = function(self, page) console.print('page ' .. page) end
ui.present()
```

### `ui.textbox` i el teclat del sistema (0.72.0)

**El cursor és la meitat important d'una caixa de text**, i aquí és **la cel·la de la lletra girada**: la lletra de sota
el cursor es pinta amb el text i el bloc és el seu rectangle **invertit** —cada nivell canviat pel seu oposat—, que és la
mateixa primitiva amb què el sistema gira la cel·la triada d'una graella o la cara d'un botó premut (0.179.37). En una
caixa de dos tons això és tinta i paper, i en una de grisos **la forma de la lletra es conserva**: un bloc ple la taparia
i un contorn seria una caixa dibuixada sobre una altra caixa. **Al final del text, on no hi ha cap lletra, el
bloc fa l'amplada d'una `M`** i no la barra de tres píxels de les primeres caixes (0.92.0, docs/90).

- **I la lletra de sota hi és sempre** (0.179.37): abans la capçalera s'aturava al cursor i la resta començava després
d'ell, o sigui que la lletra del cursor només la pintava el bloc —i mitja parpellejada era una caixa amb un forat al
text—. Ara es pinta amb el text i el bloc la gira, i la fase apagada és el text sencer i no un forat.
- **El text és una finestra**: si la línia no hi cap, cauen les lletres del començament fins que el cursor queda
  al vidre. Sense això, qui escriu al final d'una paraula llarga escriu en un lloc que no es veu (docs/90).
- **Una caixa neix sense bloc i el focus li dona** (0.189.181, l'amo: *«En una vista no pot haver dos cursors... el TextBox
  te cursor mentre no te focus! El cursor ha d'apareixer quan el control te el focus»*): the block is the focused box's and the
  system is the one that writes the field —`caret_start` when a box takes the focus, a finger or the band, and `caret_stop` when
  it loses it—, o sigui que **el segon camp d'un formulari no pot ensenyar un cursor** i una pàgina amb dues caixes en té un i
  no dos. Una app que vulgui el bloc en una caixa que no és la del focus —una pàgina que es llegeix— el diu ella (`caret = true`,
  com fa `fonts`), i `readonly` el conserva (docs/30, docs/90).
- **El parpelleig és del sistema** (0.92.0): mentre la caixa és la del teclat, el nucli gira `box.caret` cada
  sis-cents mil·lisegons i torna a pintar la cel·la del cursor amb un `du` —**la part més petita que es pot demanar al
  vidre**, una lletra, i sempre a la qualitat mínima—; l'app no ha de portar cap rellotge ni cridar `present`
  per fer parpellejar el cursor. Escriure una tecla torna el bloc a visible i reinicia el comptador.
- **I deixa de parpellejar quan no passa res** (0.179.35): sis parpellejos després de l'última cosa que l'ha mogut —un
  focus, una tecla— el bloc es queda **encès** fins a la següent. Un cursor que parpelleja mentre algú llegeix és tinta
  que no ha demanat ningú i, en aquest panell, una marca que creix: cada `du` deixa cinc setzens del que troba
  (docs/50, docs/90).
- **`mask`** dibuixa un puntet per lletra: és el mateix requadre amb els punts al lloc de les lletres, i per tant el
  cursor cau on cauria i l'amplada del que s'ha escrit no es filtra.
- **`cursor` és quants bytes hi ha abans del cursor**, no una lletra: una lletra pot fer dos bytes.
- **I el dret de la caixa és un botó que la buida** (0.184.0, l'amo: *«afegeix al control TextBox un UIButton sense vores
  a la dreta del tot amb una X negra (esborra el contingut del buffer del TextBox si es polsa)»*). És un quadre sense vora amb
  la creu d'un comandament, **de l'alçada d'una línia de la cara**, a l'extrem dret de dins del marc, i **pren la seva
  habitació del text**: una línia llarga es talla on comença la creu i no hi passa mai per sota —una lletra sota un
  comandament és una lletra que ningú no llegeix—. Posar-hi el dit **buida el `text`, posa el `cursor` a zero, dona el focus
  a la caixa i obre la banda** (el mode edició), i l'app ho sent a `on_change(self, '')` **abans que la banda arribe**: obrir la
  banda canvia la mida de la vista, i una app que té la seva pròpia còpia de les paraules torna a fer la pàgina a partir
  d'aquella còpia —la nota del rellotge tornava amb el text que s'acabava d'esborrar perquè l'app va refer la pàgina primer i
  va saber el text buit després (mesurat a l'emulador, i el subjecta
  `test_the_cross_of_a_text_box_empties_it_and_tells_the_app_first`)—. **En una caixa d'una línia la creu hi és sempre, també
  mentre s'hi escriu** (l'amo: *«El botó de "X" de la caixa de text funciona? pico i no esborra el contingut!»*): abans
  s'amagava en entrar al mode edició —l'amo mateix ho havia demanat, *«no es possible pitjar-lo quan està en mode edició, així
  que millor ocultar-lo en aquest mode»*, perquè el dit no el podia prémer— i el que veia una persona que escrivia un nom i
  després premia on era la creu és un comandament que no fa res. Ara el dibuix i el dit pregunten els mateixos dos camps i la
  creu es prem en els dos modes, o sigui que amagar-la no té cap motiu; **la finestra del text ja s'atura on comença la creu**,
  i per tant no hi ha cap lletra sota el botó. El mode edició és el camp **`editing`** —i no el `focused`, que una pàgina que es
  torna a fer deixa fals mentre la caixa nova és la que s'escriu—. **Una caixa de diverses línies manté la regla d'abans** i
  amaga la creu mentre s'hi escriu: un document esborrat amb un dit i sense camí de tornada no és un botó que s'hagi d'oferir, i
  allà la treu el `gc16` d'una passada —la passada ràpida d'aquest panell pinta i no neteja, i el marc que la treu demana una
  passada neta de la caixa i prou, que subjecta `test_the_cross_of_a_text_box_goes_away_with_the_clean_pass`—. **Una caixa
  on no hi cap (un quadre de menys de deu píxels de costat) no porta botó i el text es queda amb tot el de dins.**
- **Una tecla demana la lletra i el cursor, i no la caixa** (l'amo: *«a cada tecla es redibuixa la caixa sencera?? només
  s'hauría de redibuixar la part afectada (la nova lletra i el cursor, no?)»*). El sistema sap on era el bloc del cursor al
  vidre —l'hi va posar la darrera pintada— i la lletra cau en aquella mateixa cel·la, o sigui que una tecla marca **les tres
  cel·les d'una abans del cursor a una després**: la lletra nova, el bloc que cau a la cel·la següent i la cel·la que
  s'endú un retrocés. A la cerca del mapa una tecla demanava la caixa sencera, `346x40`, i ara en demana una quarantena de
  píxels de la seva línia —`paint 20,71 40x18` en lloc de `paint 114,14 346x40`—. **La caixa sencera es marca quan aquestes
  tres cel·les serien una mentida**: una lletra escrita al davant de text mou tot aquell text una cel·la a la dreta, i una
  finestra amb el cursor a l'última cel·la s'endú el davant de les paraules a la lletra següent. Una caixa de diverses línies
  marca la fila del cursor i les dues que una lletra pot tocar, pel mateix motiu (docs/30, docs/50).
- **`keyboard` és l'alfabet que la caixa vol** (0.91.0): `'alpha'` per defecte i `'numeric'` per a dígits. El sistema el
  llegeix quan la caixa pren el focus, i `kb:show('numeric')` també l'escriu a la caixa. **Si hi ha banda o no ho decideix
  el sistema** (0.189.118): una caixa de text és per escriure-hi i el dit hi fa sortir la banda; el que no s'escriu és
  `readonly`, que és la paraula que ho diu i que a més conserva el cursor. El tercer valor de la 0.91.0, `false`, deia el
  mateix que `readonly` amagant el cursor, i ja no fa res.

**El teclat no és un control, és del sistema, i des de 0.91.0 segueix el focus.** És una **banda** que el nucli
pinta a baix de la vista, sobre la pàgina ja composta, i que **pren el dit i el dial abans que els controls de la
pàgina**. **Quan una caixa de text que pren tecles rep el focus, la banda surt i la caixa passa a ser el target; quan
el focus se'n va a un botó, a una targeta o a la pàgina buida, la banda es tanca** (docs/30, docs/90). **I amb el dit,
la banda arriba quan el contacte s'acaba i no quan cau** (0.179.35): la banda canvia l'alçada de la pàgina, o sigui que
obrir-la amb el dit a sobre és espatllar el gest que començava allà mateix —una caixa de text que s'ha de poder
recórrer amb el dit no pot perdre la pàgina en el moment de tocar-la—. Un toc hi porta la banda; un dit que camina
hi desplaça el text (docs/30, docs/90).

**Des de 0.93.0 el teclat és una classe amb un pare comú.** `Keyboard` té la banda, el dit, el dial, el bloc de la
tecla triada i la cara; cada fill (`QwertyKeyboard`, `AzertyKeyboard`, i des de la 0.189.21 `SerialKeyboard`) només
diu el seu id, les seves files i, si és el del cable, que no dibuixa res. L'app no canvia res: `ui.keyboard()` i les
mateixes crides parlen amb el fill que el sistema tingui triat. Es tria a
la consola amb **`cfg keyboard qwerty`**, **`cfg keyboard azerty`** o **`cfg keyboard serial`** —`cfg keyboard` en dona la llista—, la tria es desa
a l'NVS i l'arrencada la torna a posar. Un teclat nou és un fill més i una fila a la llista, no una altra banda
(docs/70, docs/90).

**El tercer és el cable** (0.189.21): `serial` no pinta cap banda —`kb:height()` és **zero** i `ui.caps()` no baixa— i el
que fa quan una caixa que pren tecles el demana (`kb:show()`, o un dit sobre la caixa) és **reclamar el port sèrie** com fa
`serial.claim()`: el sistema deixa d'escriure-hi i **cada byte que arriba pel port entra a la caixa amb el focus** per la
mateixa porta que les tecles de la banda (o sigui que `on_change` el veu i el prompt no). `\r` i `\n` són el `Enter`, `8` i
`127` la tecla d'esborrar i **qualsevol byte que no sigui ASCII es descarta** (la porta de la tecla només pren una lletra per
sota de 127). Quan la caixa perd el focus —`kb:hide()`, o un dit fora— el port **torna al sistema** i el teclat només dóna
el que ell va prendre: una app que havia reclamat el port per a ella el conserva. Si el port ja era d'algú altre, `show`
falla i la banda no hi és (docs/30, docs/50, docs/90).

**I qui llegeix el cable no és qui hi escriu** (0.199.2, l'amo: *«Soluciona el teclat Serie que no va bé... no puc escriure
tranquil»*): la cessió calla els **escriptors** del sistema i prou —`serial::console()` és `nullptr` mentre el port és cedit—,
i el lector del torn demana el port amb **`serial::port()`**, que el dona sigui de qui sigui. Amb la consola per a les dues
coses, la caixa amb el focus es quedava sense cap tecla: el port era cedit, `console()` responia `nullptr`, `serve_once`
sortia i **ningú no llegia el cable**. I mentre el teclat del cable és aixecat el que arriba **no passa per l'editor de línia
del terminal** —la lletra aniria a la línia del prompt, que no és on la persona escriu—: els bytes van drets a `feed`, que és
qui els dona a la caixa amb el focus. I el nom amb què el port es va prendre **es desa** perquè el torni ell i no el qui
sigui al davant quan la caixa es tanca (docs/30, docs/50).

| Crida | Què fa |
|---|---|
| `kb.target = box` | La caixa on escriu. El sistema la mou a la caixa que pren el focus; l'app la pot escriure abans d'un `kb:show` |
| `kb:show('alpha')` · `kb:show('numeric')` | La banda surt per al target, amb el joc que es demana. **Exigeix una caixa de text viva que prengui tecles**: sense target, amb un objecte que no és una caixa, o amb `readonly`, torna `nil, E_INVAL` |
| `kb:hide()` | La banda marxa (i marxa sola quan l'app s'acaba). **No esborra el target**: una caixa que encara pren tecles la torna a obrir quan el dit hi torna; perquè no ho faci, `box.readonly = true` |
| `kb:height()` | **La banda que pren** —256 al Paper des de 0.107.0, quatre files de 64—, que des de 0.84.0 ja no cal restar de res: és el que es pregunta per pintar una barra pròpia just a sobre |
| `kb:visible()` | Si és al vidre |

**La vista de l'app és el que queda sobre la banda** (0.84.0). `ui.caps().height` i `ui.height()` diuen **636 i no 892**
mentre el teclat és al vidre, i l'app rep **`on_resize(width, height)`** quan la banda surt i quan marxa —el mateix hook
d'una vista que canvia de mida o de gir—, o sigui que una pàgina que es fa a partir de `ui.caps()` ja queda bé i no ha de
restar res. El llenç de sota no es torna a demanar (no costa ni un byte: la banda es pinta a sobre dels seus últims 256
píxels), i `ui.canvas().height` continua dient l'alçada del llenç per a qui necessiti la mida física.

```lua
local kb = ui.keyboard()
kb.target = box             -- el sistema també ho fa quan el dit hi cau
kb:show('alpha')            -- la banda primer (o el dit, des de 0.91.0)
local view = ui.caps()      -- i la vista ja és el que queda: 656
local page = ui.panel(view.width, view.height, 'vertical')

function on_resize(width, height)   -- la banda ha vingut o se n'ha anat
  page:resize(width, height)
  ui.present()
end
```

- **L'app no mana cap tecla**: cada tecla arriba a la caixa que ha nomenat, la caixa escriu el camp i tot seguit
  avisa amb `on_change(self, text)`. El **13** no és cap lletra: és el `OK`, i la caixa diu `on_enter(self)` i no
  toca el text.
- **I el 13 d'una caixa d'una línia acaba l'edició i baixa la banda** (1.1.42, l'amo: *«la caixa de text del mapa no es pot
  utilitzar... escric i <enter> no sembla fer res»*): mentre la banda és a sobre **l'app no rep cap torn** —és la pausa que
  l'amo va demanar—, o sigui que un `on_enter` que deixava la banda dreta deixava el que l'app hi havia desat **sense cap torn
  per fer-ne res**: la cerca del mapa només corria quan un dit tancava la banda de casualitat. El 13, doncs, diu `on_enter`,
  treu el focus i l'`editing` de la caixa, oblida el destí de la banda i la baixa: la pàgina recupera la seva alçada i el torn
  següent és de l'app (docs/30, docs/50, docs/90). El cas `test_the_enter_of_a_box_of_one_line_tells_the_app` ho mesura amb
  una app que compta els seus torns.
- **I `on_enter` pot dir que es queda la banda** (1.1.43): si el ganxo **torna `true`**, el sistema no fa res més —la caixa
  conserva el focus, l'`editing`, el destí de la banda i les seves tecles— i el que vingui després ho escriu l'app. És el que
  fa la pàgina del teclat de Bluetooth (`btkbd`), que envia l'enter a l'altre aparell, buida la caixa i **segueix escrivint-hi**:
  amb la regla de la 1.1.42 el primer enter li prenia les tecles. Un ganxo que no hi és, que no torna res o que torna un fals
  deixa la regla del sistema, que és la de dalt; `test_the_enter_of_a_box_can_keep_the_band_when_the_app_says_so` ho mesura amb
  dues lletres i dos enters.
  **I al teclat del cable**, que no té banda al vidre, el mateix vol dir que el tros de bytes s'acaba on s'acaba l'edició: un
  enganxat de dues línies en una caixa que tanca l'edició al primer `\r` no té on posar la segona, i el nucli ho diu al
  registre en lloc de fer-la desaparèixer en silenci (docs/30, docs/50, docs/90).
- **El focus de la pàgina i el del teclat són el mateix quan hi ha un dit** (0.91.0): un dit sobre una caixa
  l'enfoca (`focused`) i li dona el teclat; un dit sobre un botó enfoca el botó i tanca la banda; un dit fora de tot
  control treu el focus, tanca la banda i oblida el target. **Les caixes de text són objectiu del dit i no del dial**:
  el dial no les recorre, i la banda que ja és al vidre és la que pren les tecles. En una placa sense dit, l'app obre
  la banda amb `kb:show()`.
- **Una banda no s'obre sense caixa** (0.91.0): `kb:show` sense target, o amb una caixa que diu
  `readonly`, és `E_INVAL`; una caixa amb `readonly` tampoc no obre la banda quan el dit hi cau. El
  que sí que fa el dit sobre una caixa de només lectura és posar-hi el cursor i deixar-lo desplaçar si té `on_swipe`.
- **Les fletxes del dial caminen les tecles** i el centre prem la que hi ha: una placa de tres tecles també pot
  escriure. El recorregut va **per les tecles que es veuen**, en l'ordre en què es pinten, i no per una graella de
  caselles buides (0.83.0).
- **La tecla on ets s'inverteix** i la resta són lletres i prou: des de 0.83.0 el teclat no dibuixa cap botó, i el
  que diu «aquesta és la que prems» és el bloc de tinta.
- **Les lletres són una tipografia de debò** (0.85.0): `DejaVu Sans Bold` de `/fonts`, dibuixada amb
  `font::load_ttf`, i la cara 5 × 7 del sistema només quan el disc no porta `/fonts`. El joc alfa és un QWERTY
  esglaonat —la fila de la `a` va mitja tecla més a la dreta que la de la `q`— amb la **barra d'espai** al seu lloc,
  la tecla de **majúscules** (`MAY`) a l'esquerra de la `z` i la de **retrocés** a la dreta de la `m`. Les tecles
  que no són lletres es dibuixen amb el signe i no amb la paraula: el **pentàgon amb una creu a dins** per esborrar
  (0.107.0), ↵ per l'enter, i la paraula `space` per la barra.
- **Els dos símbols dibuixats són una sola peça i estan centrats** (0.109.0): el traç d'una diagonal es dibuixa
  **centrat a la seva línia** —abans cada pas posava el bloc del traç a la cantonada, i la creu del retrocés sortia mig
  traç cap a la dreta i tocava el costat del pentàgon—, la creu es mesura des del **cos** del pentàgon i no des de la
  caixa, i la barra de l'enter **arriba al traç que baixa**, amb la punta a l'extrem esquerre; abans la barra s'acabava
  `head` píxels abans del traç i la tecla es veia com dos segments amb un forat. El símbol fa **tres cinquens de
  l'alçada de la tecla** (38 píxels en una tecla de 64): amb dos cinquens, vint-i-cinc, el pentàgon i la creu es toquen.
- **La tecla fa 64 píxels d'alt i la lletra ocupa l'alçada de la tecla** (0.107.0): abans eren 44 i la lletra es
  quedava en dos passos de cos —divuit píxels en una banda de cent setanta-sis—, i l'amo ho va dir tal com es veu al
  vidre: *«el teclat ha de ser més alt i amb tecles i lletres més grans, gairebé no es poden polsar»*. Aquest panell
  llegeix un dit a uns sis píxels per mil·límetre, o sigui que 64 és una mica més d'un centímetre, el més petit que un
  polze prem sense mirar. **La banda no passa mai de dos cinquens de la vista** i, en un vidre petit, s'encongeix ella
  (mínim 32); el sostre de la lletra és **5 passos**, que és el que cap al bloc de noranta-sis píxels del glif de quatre
  mostres.
- **Cada lletra es pinta a doble mida i cada píxel de la tecla en decideixen quatre mostres** (0.85.0, 0.179.36):
  la cara dona corbes i el bloc del glif és de doble mida, o sigui que la diagonal d'una `x` es decideix amb quatre
  mostres i no amb una escala de píxels. **I el que arriba al vidre són dos nivells i no quatre** (0.179.36): la tinta
  de la tecla o el seu paper, i res entremig —`el teclat usa blanc i negre bàsic per poder-se pintar i esborrar
  ràpidament`—. El fitxer són **8,5 KB** de la memòria extra i es té mentre la banda és al vidre.
- **`MAY` és un bloqueig i no un shift** (0.85.0): premut, totes les lletres es pinten en majúscula i la tecla queda
  girada; **es queda així fins que es torna a prémer**. Una lletra no el desactiva —un shift d'una lletra és el d'un
  telèfon, i una pàgina que s'escriu amb el dial vol el mode on la persona l'ha posat—.
- **Prémer una lletra no repinta la banda** (0.85.0, i des de 0.179.36 tampoc amb el dit): el que canvia és la caixa,
  i el dibuix del teclat només es torna a fer quan canvia el bloqueig, l'alfabet, o quan la pàgina passa per sobre de
  la banda (`ui.clear`, un rectangle o un píxel): la banda viu al llenç i el sistema la torna a posar al següent
  `present`. **El dit escriu i no mou el bloc del dial**: el bloc és el punter del dial i el dit és el seu propi punter,
  o sigui que una tecla premuda amb el dit no canvia ni un píxel de la banda —abans movia el bloc dues cel·les per cada
  lletra escrita, i això era un `gld16` de quatre-cents cinquanta mil·lisegons per lletra— (docs/50, docs/90).
  **I el canvi de caixa o d'alfabet no espera l'app**: és una pintada que el nucli fa ell mateix al torn de la tecla,
  perquè una app que només espera no presenta mai (docs/30, docs/50).
- **La banda fa quatre files en els dos jocs** (0.83.0): un canvi de joc canvia les tecles i no l'alçada, o la
  pàgina que s'ha col·locat a sobre es mouria en prémer el `123`.
- **La banda es pinta amb `gld16` i no amb `du`** (0.83.0, 0.179.36): un joc nou posa tinta on hi havia les lletres del
  vell, i una actualització ràpida deixa les velles a mig esborrar —dos teclats a la mateixa banda, que és el que es va
  veure a la banqueta en canviar de joc—. El `du` costa cent vint mil·lisegons però **deixa cinc setzens** del que
  troba, o sigui que no esborra; `gld16` en deixa dos, aterra al nivell i **no fa cap parpelleig**, i és el més ràpid
  dels tres que esborren (`gl16` i `gc16` són els altres dos, i parpellegen els dos) (docs/50, docs/90).
- **I només s'envia al vidre el que ha canviat** (0.83.1): la banda es pinta al llenç a cada `present` perquè és la
  capa de sobre, però una lletra, un espai o un retrocés **no en canvien cap píxel** i no en marquen cap. El bloc de la
  tecla que es mou són dues cel·les, i el canvi de joc o de caixa és la banda sencera. Sense això el teclat
  **parpellejava a cada sis-cents mil·lisegons**, que era el que l'app que hi escrivia trigava a fer parpellejar el
  cursor de la seva caixa; des de 0.92.0 el parpelleig és del sistema (docs/50, docs/90).

- **Una pàgina que es tecleja ha de pintar el que ha teclejat, i amb una qualitat que neteja** (0.84.1). Un `du`
  deixa **cinc setzens** del que hi havia —és la gràcia del mode ràpid i el que fa que la pàgina es vegi com una
  pàgina de tinta— i en una caixa de text això són les lletres de la tecla anterior a sota de les noves, que és el que
  es va veure en una pàgina que es teclejava amb cinc tecles. El que fa una app que escriu és `ui.present('gl16')` al seu `on_change`
  —una neteja amb un parpelleig— i deixar el `du` per al cursor, que és un bloc i el neteja la tecla següent.
  **Una app que no presenta no pinta res**: la caixa guarda el text i el vidre no se n'assabenta fins al pròxim
  `present`, o sigui que un teclat que «no funciona» pot ser una pàgina que no es torna a pintar mai.

```lua
local box = ui.textbox(view.width - 32, 56)
box.scale = 3
box.cursor = 0
box.on_change = function(self, text)
  console.print('now "' .. text .. '"')
  ui.present('gl16')                -- el text va al vidre, i net
end

local kb = ui.keyboard()
kb.target = box
kb:show('alpha')
view = ui.caps()                  -- i el que la pàgina té és el que queda: 656 (0.84.0)
ui.present()
```

Una caixa, el teclat, el cursor que parpelleja i el que diu el `on_enter` són la pàgina sencera.

### `ui.dialog`: una targeta i dues portes (0.73.0)

**Un diàleg és una targeta opaca sobre la pàgina** —el marc de tres píxels és el que diu que és a sobre i no una
part de la pàgina— amb un títol, un **missatge que s'ajusta en línies** i dues portes.

- **El missatge no es talla amb `...`**: una targeta que diu mitja pregunta és una targeta que ningú no pot
  contestar. Les línies trenquen on hi caben (a l'últim espai que hi entra) i l'espai que queda sobre les portes és
  el que decideix quantes n'hi ha — sis com a molt (docs/90).
- **`emphasis` diu quina porta és la de defecte** i s'inverteix (tinta amb les paraules en paper); **`choice` diu on
  és el dial** i porta l'anell. Dos senyals perquè en aquest vidre no hi ha color per dir «aquesta és la bona».
- **Les fletxes caminen les dues portes** i el centre prem la que hi ha: `on_accept(self)` o `on_cancel(self)`.
- **El dit tria la porta que toca**, no la que tenia l'anell: la geometria de les portes és una sola i la pregunten
  el dibuix i el dit (docs/90).
- **Tancar la targeta és de l'app**, amb la regla del vell: llegir l'acció, tancar i després executar-la —així una
  acció pot reiniciar la placa sense la targeta a sobre (`OLD/PaperOS/src/ui/modal.h:44`).
- Una targeta estreta posa **una sola porta** a tot l'ample; la que es diu és l'`accept`.

```lua
local card = ui.dialog(380, 260)
card:place(80, 200)
card.title = 'Delete?'
card.text = 'This card deletes every note you wrote and there is no way back'
card.note = 'Only yours'
card.accept = 'Delete'
card.cancel = 'Keep'
card.emphasis = 1                       -- el cancel·lar és el de defecte
card.on_accept = function(self) console.print('deleted') end
card.on_cancel = function(self) console.print('kept') end
ui.present()
```

Una targeta i prou és el que cal per provar el diàleg amb el dial i amb el dit: `ui.dialog` torna la porta
que l'usuari ha triat, o `nil` si l'ha tancada.

- **El missatge té la sala que queda dins la targeta i no la de la pàgina** (0.171.0): fins a la 0.170.2
  el compte de línies barrejava la fila del text —mesurada dins la targeta— amb la fila de les portes
  —mesurada dins la pàgina—, i una targeta que no era a la primera fila del vidre es quedava amb **zero
  línies de missatge** i només ensenyava el títol. Es va trobar amb la targeta de `wipe` sobre l'emulador
  (9/11) i ara la sala es mesura dins la targeta, que és el que el dibuix sempre havia volgut dir
  (docs/30, docs/90).
- **Una targeta sobre la pàgina pren el dial, el dit i el centre, i els torna quan se'n va** (0.172.0 i
  0.172.1): mentre un `ui.dialog` és viu, **les úniques parades del recorregut són la targeta i el que hi
  ha dins**, o sigui que una fletxa o el centre no poden caure en un control de la pàgina del darrere i una
  persona no pot contestar sense voler una pregunta que no ha llegit. El control que tenia l'anell el perd
  (i l'app ho sent a `on_focus(self, false)`, 0.173.1) i la targeta el pren; **quan la targeta marxa, l'anell
  torna a aquell control** en el mateix `present` que tanca la targeta, o sigui que una app no ha de cridar
  `ui.focus(card)` ni tornar el focus a mà —l'única cosa que li toca és tancar la targeta quan en rep la
  resposta—. **I un dit que cau fora de la targeta és el seu cancel·lar**: el toc no arriba a la pàgina del
  darrere, i el contacte queda gastat, perquè el dit que ha tancat una pregunta no premi el botó que hi havia
  a sota (0.173.1). **Un `ui.menu` obert i el desplegable d'un `ui.menu_bar` també són targetes** (0.192.39, l'amo:
  *«Si un menú contextual està desplegat només hi han les seves opcions i fora del menú … Es tanca com el teclat virtual o
  un modal: tocant fora»*): mentre un és obert, el camí del dit només veu la targeta, i un dit que cau fora **crida
  `on_cancel` de l'app i després el sistema plega el menú** —un `ui.menu` s'allibera i un desplegable posa `open = 0`—, o
  sigui que l'app ha de fer dues coses i prou: dir `menu.on_cancel = function(self) self:release(); menu = nil end` i no
  tornar a obrir-lo mentre la variable no sigui `nil`. Un `ui.month` no és una targeta i no té aquesta regla (docs/30,
  docs/90).
- **I la targeta no té píxels propis, o sigui que el forat que deixa s'ha de tornar a pintar** (0.173.2 i
  0.173.3): una targeta sense buffer pinta la seva tinta **dins dels píxels de la pàgina**, i ningú no guarda una
  còpia del que hi havia a sota. Quan l'app la deixa anar, el requadre queda **degut a la pàgina**, i qui el paga
  depèn d'una sola cosa: **si la vista té un `on_draw`**.
  - **Amb `on_draw`, el forat el pinta l'app** (0.173.3): el `present` crida el dibuix de la vista **tallat en
    aquest requadre**, i el que l'app hi pinta és la pàgina com la vol, **primitives incloses**. El sistema **no hi
    posa paper**: fer-ho seria pintar paper sobre una pàgina que algú altre repinta tot seguit, i el requadre es
    pintaria dues vegades —una rentada de `gl16` i el dibuix de l'app a sobre, dues passades de tinta per a un sol
    forat—. És el camí preferit i el que vol dir tenir un `on_draw` a la vista.
  - **Sense `on_draw`, el forat és paper** (0.173.2): el sistema **omple el requadre amb el paper de la pàgina**
    —el nivell de l'últim `ui.clear` de l'app, i blanc si no n'ha fet cap— i **demana a cada control que hi havia
    dins que es pinti una altra vegada**, amb buffer propi o sense. El requadre es dibuixa **amb el radi de la
    targeta** (dotze píxels), perquè les cantonades arrodonides són de la pàgina i no de la targeta. Una pàgina de
    targetes, botons, etiquetes i canvas torna sencera tota sola —el cas de `wipe`—; **el que hi hagi pintat amb
    primitives** (`ui.text`, `ui.rect`, `ui.line`…) **es perd**, perquè una primitiva no és cap control i no sap
    dibuixar-se.
  - **La recepta**: una app que pinta la seva pàgina a mà posa `ui.root().on_draw` i **no ha de fer res més** quan
    una targeta marxa —el sistema li demana el requadre i prou—. L'editor ho feia a mà (`ui.clear` i tornar a
    pintar-ho tot quan la targeta tancava); amb `on_draw` això és la mateixa funció que ja té (docs/30, docs/90).
- **Una pàgina que una app aixeca com una pregunta és una targeta amb `modal = true`** (0.192.40): a `ui.panel` that covers the
  glass —with its own paper (a `ui.label` of background), its title and its doors— is a card in everything but its name, and the
  field `modal = true` says so. **Mentre és a sobre, el dit només veu la targeta** i la pàgina del darrere no respon —which is what
  keeps a button of the question from pressing the row under it—, i **el cursor d'una caixa calla** (una pintada d'una cel·la sota
  una targeta és una pintada que ningú veu). A card of the system over it —a `ui.menu`, a `ui.dialog`, the dropdown of a bar— **is
  the one that answers**, and a finger outside the app's card does nothing unless the app gives it an `on_cancel` (docs/30,
  docs/50, docs/90).

### `ui.sparkline`, `ui.chart` i `ui.pie`: la forma d'uns números (0.74.0, i el gràfic a la 0.189.144)

- **`ui.sparkline`**: una barra per mostra, la més vella a l'esquerra, i **l'alçada contra el pic de la finestra** i no
  contra un màxim fix —la forma es llegeix igual amb una escala de deu que amb una de deu mil, i això és el que es
  demana a un sparkline—. Una mostra que no és zero **sempre ensenya un píxel**: un u per cent en un gràfic de quaranta
  és menys d'un píxel, i una barra de res es llegeix com un zero.
- **`top` és la segona sèrie i es dibuixa buida**: quan les dues dades són parts d'un mateix total (el temps despert i
  el temps adormit d'un interval), la de baix és sòlida i la de dalt només la vora, i la proporció es veu abans de
  llegir cap número. És el que el vell va aprendre a `sparkline.h`.
- **`ui.pie`**: quatre porcions com a molt, els angles de la seva suma, i **el pastís comença a les dotze i gira cap a la
  dreta**. Els tons són `color`, `color+4`, `color+8` i `color+12` (tallats a 15): l'app els pot calcular igual per a la
  llegenda, i per això el control no torna cap número de color.
- **I cada porció es talla a 65535** (0.192.36): un valor més gran no és un error, és un sostre, i un pastís que rep
  **microsegons** —el que mesura el nucli— el passa de llarg de seguida, o sigui que les porcions que no són iguals surten
  iguals. El que ha de viatjar és la **proporció** petita (dècimes de punt, per exemple) i el número de debò, a la llegenda, que
  és el que va fer el `stats` quan va ensenyar tres porcions del mateix color.
- **`ui.chart` és el gràfic que diu els números i l'hora** (0.189.144): el sparkline és la forma d'unes mostres i no en diu
  cap número; una pàgina que ha de respondre *«quant, i quan»* —la bateria de les últimes hores, la temperatura d'un dia— vol
  les dues puntes de l'escala escrites a l'esquerra i l'hora de les dues puntes de la finestra escrites a baix. **L'escala és
  la de la finestra** (un 96 % que baixa a 92 % en sis hores és una línia recta sota una escala de zero a cent) i **l'aire
  d'un punt per sobre i per sota no creua el rang físic**, que és el que l'app diu amb `min`/`max`: una bateria plena encara
  diu 100.
- **I la finestra és de l'app, no del control**: el control dibuixa les mostres que li donen, amb l'hora de cada una. Una
  finestra d'una hora, de sis o d'un dia és una decisió de la pàgina —quantes mostres passen i quines—, i el que el control
  fa és dir-les amb una escala honesta. **Els minuts han de pujar**: un rellotge que va enrere és una sèrie sense línia del
  temps, i el que la pàgina ha de fer és donar-li els minuts en negatiu i deixar que l'eix digui `no clock` (docs/60).
- **I el forat es diu**: sis mostres perdudes —la placa apagada, l'alarma que no ha arribat— són un forat al registre, i la
  línia es talla allà. Ajuntar les dues bandes amb un segment recte diria que el nivell va anar suaument d'un valor a l'altre,
  i això no ho ha mesurat ningú.
- **Les tres són de només mirar**: no són enfocables i no tenen estat. Una gràfica no es prem, i el que canvia són les
  dades, que les posa l'app.
- **I la finestra es pot quedar quieta** (0.192.50, l'amo: *«si s'omple la gráfica es va desplaçant cap a la dreta (scroll)»*): amb
  `span`, l'esquerra del gràfic és **l'última mostra menys aquest span** i no es mou quan n'arriba una de nova —la nova entra per la
  dreta i la més vella surt per l'esquerra—, i les que ja són fora de la finestra no es dibuixen. Sense `span` el que fa la corba és
  tornar-se a escalar a cada mostra, que és el dibuix de sempre i el que vol una pàgina que només ensenya un registre. Una pàgina que
  mostreja, en canvi, vol veure el moviment: `apps/stats` hi posa **mitja hora** (cent vuitanta-una mostres de deu segons, amb la
  història a la seva sessió i un `tick` que en pren una quan la pestanya no és al vidre, 0.192.60) i **ja no li cal el `span`**: la
  finestra la talla la història que té, o sigui que el que es veu és sempre la darrera mitja hora de debò i la corba camina sola
  quan s'omple (docs/30, docs/90).
- **I quatre camps més, que la `Meteo` va demanar** (0.189.169): `decimals` (0, 1 o 2; **el valor arriba multiplicat** per la
  potència de deu, o sigui que un termòmetre dona centèsims amb `decimals = 1` i el número de la banda surt `22.5`), `left` i
  `right` (**els dos textos de l'eix són de l'app**, perquè una finestra d'un dia diu una hora i la d'un trimestre una data, i
  això un control que només rep minuts no ho pot saber) i `gap` (els minuts de forat; **`0` vol dir «no hi ha forat
  possible»**, que és el que demana una sèrie que l'app ja ha aprimat, perquè dos punts separats pel seu propi mostreig no són
  un forat del registre). Sense dir-ne cap, el dibuix és el de la 0.189.144: zero decimals, l'hora que calcula el control i un
  forat de seixanta minuts. **I el signe d'un número que no arriba a la unitat es conserva** (0.189.174): la divisió entera
  d'un valor entre −1 i 0 dona un zero sense signe, o sigui que una guia de `-0.5` s'escrivia `0.5` —el color de la guia no
  és el número, i un gràfic de temperatures que travessa el zero deia mitja veritat—.
- **Els números de la banda els mesura el control i no el fitxer**: la banda és el número més ample dels tres més el tros de
  guia que surt del marc, i el número és el de dalt (el `max`), o sigui que una pàgina que vulgui posar un altre dibuix al
  costat —les barres de la humitat de la `Meteo`— compta la seva banda amb el mateix número i la mateixa cara, i els dos
  gràfics comparteixen el marge esquerre i l'eix del temps.
- **Un gràfic no compara la seva taula**: dues taules de Lua no són mai la mateixa, així que assignar `samples` o
  `slices` és sempre un repintat. És el que vol una app que acaba de mesurar una cosa.

```lua
local chart = ui.chart(500, 300)
chart.values = { 96, 95, 95, 94 }
chart.times  = { 540, 570, 600, 630 }   -- el minut del dia; negatiu si la placa no té rellotge
chart.suffix = '%'
chart.gap = 180                         -- sis mostres perdudes són un forat; 0 = no n'hi ha cap
chart:place(20, 140)

local spark = ui.sparkline(300, 60)
spark.samples = { 12, 18, 9, 24, 20, 31, 28, 33 }
spark:place(20, 100)

local pie = ui.pie(160, 160)
pie.slices = { 5, 3, 2 }
pie:place(20, 200)
ui.present()
```

### `ui.month`: el calendari (0.75.0)

- **Set columnes i sis setmanes sempre**: un mes que comença en diumenge en necessita sis, i una fila que apareix al
  març i desapareix a l'abril mou tot el que hi ha sota el calendari.
- **Els noms dels dies els posa l'app** (`weekdays`, set cadenes): com es diu un dimarts és una llengua, i la llengua
  no és del nucli. La setmana comença en **dilluns**.
- **Quin dia de la setmana cau el dia 1 i quants dies té el mes els sap el nucli** (`kernel/calendar.h`, i la regla del
  traspàs una sola vegada a `hal::is_leap_year`): el dial s'atura a l'últim dia del mes perquè pregunta a la mateixa
  funció (docs/50, docs/60).
- **Dos senyals, i el de dalt segueix el teclat**: el dia on ets s'**inverteix** i el d'avui porta **una anella**; en aquest
  vidre no hi ha color per a dues coses. **I la inversió és el cursor i només es dibuixa mentre les tecles s'usen** (0.190.275,
  l'amo: *«El recuadre negre usa'l per el focus de teclat (aquest model T5S3 no en té)»*): la regla és la dels altres controls
  —`g_ui_ring_shown`, que és fals fins que arriba una tecla de debò i torna a caure amb el primer dit—, o sigui que en una placa
  d'un sol botó i cap fletxa, com la T5 E-Paper S3 Pro, el que queda al vidre és **només l'anella d'avui**, que és el senyal que
  no menteix. El dit no camina: tria, i per això no necessita cap cursor. **I l'anella va endins, no a la vora** (0.190.274, l'amo: *«De quina forma marcaríes el dia actual al calendari?»*):
  era un marc d'un píxel a un píxel de la casella, i amb caselles de setanta-un píxels els marcs de dues veïnes queden a dos
  píxels l'un de l'altre —o sigui que l'ull ho llegia com una **línia de graella** i no com «avui»—. Ara és **una anella de dos
  píxels, quatre píxels endins i amb les cantonades arrodonides** (radi vuit, el de la targeta del sistema), que és el que feia el
  calendari del paper (`c.inset(6)`) amb la tinta d'aquest vidre: la
  forma és diferent de les altres dues (la casella del triat és plena, el punt de les cites és un disc) i deixa un píxel d'aire
  sobre el punt. **Sobre la casella triada l'anella es dibuixa en paper**, com el número i el punt, perquè una marca de tinta
  sobre tinta no hi és.
- **Els dies amb alguna cosa porten un punt** (`marks`, 0.189.171): l'app diu quins són i el dibuix els converteix en un
  punt sota el número, que és el que fa el calendari del paper. Va en el to del paper quan la cel·la és la triada, perquè
  si no el punt desapareixeria sota la tinta. El control no en sap res, de què és «alguna cosa»: això és de l'app
  (l'`Agenda` hi posa els dies amb esdeveniments).
- **I el punt és un disc, no una engruna** (0.190.270, l'amo: *«no marca els dies amb cites amb un cercle farcit negre
  sota els números com feia l'anterior»*): nou píxels de diàmetre —el pes dels vuit del paper, que allà era un quadre
  perquè *«a eight pixels a circle drawn by hand is a square with the corners bitten off»*—, centrat sota el número i amb
  sis píxels d'aire. El número i el punt es tracten com **un bloc que es centra a la casella**, i la plaça del punt es
  descompta a totes les cel·les igual perquè tots els números caiguin a la mateixa línia encara que el mes en tingui un de
  sol; una casella massa baixa per al bloc no dibuixa el punt i no deixa mai el número desplaçat.
- **Les fletxes caminen els dies** i el centre en tria un amb `on_pick(self, day)`; **un dit tria el dia on és**, amb
  les mateixes cel·les que el dibuix.

```lua
local grid = ui.month(300, 300)
grid.year = 2026
grid.month = 11
grid.selected = 3
grid.today = 5
grid.weekdays = { 'dl', 'dt', 'dc', 'dj', 'dv', 'ds', 'dg' }
grid.marks = { 3, 18, 24 }
grid.on_pick = function(self, day) console.print('day ' .. day) end
ui.present()
```

### `ui.menu`: el menú contextual (0.76.0)

És el control que surt **sobre la pàgina quan una persona pregunta què es pot fer amb una cosa**. L'app el crea, li diu
les opcions i el col·loca on vol —normalment on és el dit, i per això és contextual—, i la resta és del sistema.

- **Les opcions són paraules i no icones**: una paraula diu què fa i no s'ha d'endevinar. I **no porta cap fila de
  «Tanca»**: el dit fora de la targeta i la tecla enrere ja són la sortida, i una fila de «Tanca» en un menú de tres és
  la quarta opció.
- **Una opció que l'app no pot fer ara s'amaga i no es mostra morta** (`hidden`): aquest vidre té dos tons i no hi ha
  manera de dibuixar una fila desactivada que es distingeixi d'una d'activa, i una fila que sembla que fa una cosa i no
  en fa cap és pitjor que no tenir-la. Una opció amagada **no ocupa lloc, no es pot tocar i el dial no hi passa**.
- **Una opció per caixa, i una columna abans de la següent**: un menú de quatre en una targeta ampla són dues columnes
  de dues, i les columnes es reparteixen senceres. **Cap caixa fa menys de 52 píxels d'alçada** —el mínim que aquest
  sistema es permet per a res que s'hagi de tocar amb el dit— i les caixes **creixen** fins a omplir la targeta: tres
  opcions en una targeta alta són tres portes altes.
- **La fila és una línia de paraules i no una tecla** (0.177.0): la paraula escrita sobre el paper de la targeta, i **la
  fila on és el dial, una banda de tinta d'extrem a extrem amb la paraula girada** —el menú contextual del projecte del
  paper, `MenuBar::draw()`, i no una pila de tecles amb la cara aixecada quatre píxels i una ombra a sota— (docs/92).
- **Dos senyals, com al calendari**: la fila del dial és la banda de tinta, i l'opció de `primary` porta **un filet d'un
  píxel**, que és tot el que queda del marc de tres d'una tecla. La fila del dial no en porta cap, perquè la banda ja ho
  diu tot.
- **`tag`** és una paraula curta **al final de la fila**, a la dreta («sys» per a una app del sistema, «lua» per a un
  guió), i va en el to `dim`, perquè el que una persona llegeix és l'etiqueta.
- **Les fletxes caminen les opcions que són a la targeta** (les amagades les salta) i **el centre en tria una** amb
  `on_pick(self, index)`, on `index` és el número de l'opció dins d'`items`. **Un dit tria la caixa que prem**, no la
  que tenia l'anella. **Tancar el menú és de l'app**: la regla de sempre, llegir l'acció, tancar i llavors fer-la.
- **Una pàgina que una app aixeca com una pregunta és una targeta amb `modal = true`** (0.192.40): `ui.panel` que cobreix el vidre,
  amb el seu paper (un `ui.label` de fons), el títol, les seves portes i `card.modal = true`. Mentre és a sobre, **el dit només
  veu la targeta** i la pàgina del darrere no respon —que és el que fa que un botó de la pregunta no acabi prement la fila que hi
  ha a sota— i **el cursor d'una caixa calla**. Una targeta del sistema (un `ui.menu`, un `ui.dialog`, un desplegable) que hi hagi
  a sobre seu **mana ella**, i un dit fora de la targeta de l'app no fa res si l'app no li posa `on_cancel` (docs/30, docs/90).
- **I el dit de fora el tanca el sistema** (0.192.39): mentre el menú és obert, **la pàgina del darrere no veu el dit** —
  un menú desplegat no és una capa que es pugui traspassar, i el que queda a sota no és una resposta a res—. Un contacte
  que cau fora de la caixa crida el teu `on_cancel(self)` i després **allibera el menú** (si tu no ho has fet abans), o
  sigui que l'app ha de fer exactament dues coses:
  ```lua
  menu.on_cancel = function(self)
    self:release()
    menu = nil          -- sense això, el `if menu ~= nil then return end` no el deixa tornar a obrir
  end
  ```
  El contacte queda gastat, com el d'una targeta: el dit que ha tancat un menú no prem la fila que hi havia a sota.
- **Si `index` apunta a una opció amagada no es dibuixa cap anella** —l'app està assenyalant una cosa que no és a la
  targeta— i la primera fletxa la porta a la que hi ha en aquella direcció. I una targeta que no hi cap és una targeta
  que l'app ha mida malament: les opcions que no hi tenen caixa no es dibuixen.
- **Una targeta que apareix sota un dit que ja hi és es pressa amb aquell mateix dit**: el nucli el veu al torn
  següent, el prem i, en aixecar-lo, tria l'opció on és el dial —la primera—. Per això **un menú contextual s'obre quan
  el dit s'aixeca** i no quan toca (`apps/menu` ho fa així): un menú amb «Delete» a dins que es dispara perquè el dit
  que l'ha demanat encara hi era no és un detall.

```lua
-- Un menú contextual: surt on és el dit i fa una cosa amb allò que hi ha allà.
local card = ui.menu(300, 220)
card.title = 'Note'
card.items = {
  { label = 'Open', tag = 'lua' },
  { label = 'Rename', hidden = true },   -- res a renombrar encara
  { label = 'Delete', primary = true },
}
card.on_pick = function(self, index)
  console.print('option ' .. index)
  card:release()                         -- tancar-lo és de l'app
end
card:place(80, 200)                      -- o on era el dit quan es va aixecar
ui.present()
```

### `ui.menu_bar`: la barra de menús (0.77.0)

Una fila de paraules amb una línia a sota i **el menú que penja de la paraula que està desplegada**. És el control d'una
pàgina amb feina a fer —un editor, un gestor de fitxers— on les accions no caben en botons.

- **Cinc paraules i setze entrades com a molt**, i **un sol nivell**: una entrada no porta submenú, perquè on s'obre un
  submenú és una decisió de dibuix que aquest sistema no ha pres (el vell va fer la mateixa tria). Les paraules que no hi
  caben es reparteixen en columnes iguals, perquè una paraula amb el final tallat no la llegeix ningú.
- **El marc del control és tota la pàgina i el control només en pinta dues caixes**: la fila i el menú desplegat. La
  resta és de l'app, i per això una barra que dona tota l'alçada de la pàgina no esborra el que hi ha a sota (docs/90).
- **Una entrada que l'app no pot fer ara es desactiva** (`enabled = false`) i es dibuixa **en el to `dim`**, i **no
  s'amaga**: al contrari que al menú contextual, la fila es queda on és perquè el menú no canviï de mida el dia que
  torno a estar disponible. I **no respon ni al dit ni al dial**.
- **Una ratlla (`'-'`) és una línia entre dues entrades**, amb el seu aire: no és una fila que el dit premi ni una parada
  del dial.
- **Una X és una caixa amb el mig marcat** (`checked`): dos tons i cap gris, o sigui que «està encesa» és la caixa que té
  la X a dins i «està apagada» la que està buida. **Perquè la caixa buida surti hi ha d'haver el camp**, encara
  que sigui `checked = false`: una entrada amb el camp és un interruptor i una entrada sense el camp és una ordre, i
  així es distingeixen sense cap paraula. **Qui sap l'estat és l'app**: ella escriu `checked` i torna a donar la taula
  d'`items`, que és sempre un repintat.
- **El dit**: a un títol plega o desplega el seu menú (i el títol desplegat s'inverteix); a una entrada la posa al dial i
  **el deixar anar tria**. **El dial**: amb un menú desplegat, les fletxes caminen les entrades que es poden triar i el
  centre tria; **sense cap menú, la fletxa torna al recorregut del dial**, que és el que impedeix que una pàgina amb una
  barra sigui un cul-de-sac.
- **Una elecció crida `on_pick(self, title, entry)` amb el menú ja plegat**: la regla de sempre, llegir l'acció, plegar i
  llavors fer-la. `title` i `entry` són els números dins d'`items` del títol i del seu menú.
- **I el desplegable és una targeta** (0.192.39): mentre un és obert la pàgina del darrere no veu el dit, i un contacte
  fora crida `on_cancel(self)`, posa `open = 0` i **neteja el rectangle que la targeta havia pintat** —la barra no té
  buffer i la seva tinta viu als píxels de la pàgina, o sigui que plegar-se sense netejar-lo deixava el menú pintat a
  sota, amb les files de debò a trossos (docs/30, docs/90)—. Un toc a la barra que no encerta ni un títol ni una entrada
  també plega, i **no executa l'`index` que hi havia d'abans**.
- **Un desplegable es plega abans que el següent s'obri** (0.192.44, l'amo: *«Quan un menú contextual s'obre, tanca els
  demés oberts … al passar de menú en menú horitzontalment es van desplegant i no estanquen fins sortir del menú»*): el
  títol que es toca plega el menú que hi havia **en el mateix pas** i obre el seu, o sigui que a la pàgina no hi ha mai
  dues targetes de menú i l'app no ha de fer res per això. El rectangle que queda es torna a paper i els controls que hi
  havia a sota tornen sols —els que tenen buffer es componen del seu buffer i els que no el tenen es tornen a dibuixar—,
  i només aquell rectangle es pinta (docs/30, docs/50, docs/90).

```lua
local bar = ui.menu_bar(500, 300)
bar:place(20, 40)
bar.items = {
  { title = 'File', items = { {label = 'Open'}, '-', {label = 'Save'},
                             {label = 'Quit', enabled = false} } },
  { title = 'View', items = { {label = 'Wrap', checked = true},
                             {label = 'Read Only', checked = false} } },
}
bar.on_pick = function(self, title, entry)
  console.print('menu ' .. title .. ' entry ' .. entry .. ' (open ' .. self.open .. ')')
end
ui.present()
```

### `ui.textbox_multiline`: el camp de diverses línies (0.78.0)

El germà d'`ui.textbox` amb lloc per caure-hi: **el mateix marc, el mateix cursor de bloc i el mateix cursor en bytes**.
El que canvia és què fa amb un text que no hi cap.

- **La finestra segueix el cursor**: el text no es desplaça sol, les files que es veuen són les que contenen el cursor, i
  quan el text és més curt que la caixa les files queden a dalt on les va escriure la persona. Un camp de diverses línies
  que deixa escriure fora del vidre és un camp on ningú veu el que tecleja (docs/90).
- **`wrap` és una manera de pintar i no un canvi del text**: apagat, una fila és una línia i una línia més llarga que la
  caixa es talla a la vora; encès, una fila es parteix a l'últim espai que hi cap —i l'espai que parteix no es dibuixa—.
  **No s'escriu ni un byte dins del text** de cap de les dues maneres.
- **On acaba una fila i on és el cursor surten d'una sola funció**, o sigui que el cursor del dibuix i el cursor del dit
  no es poden contradir; **el cursor és un bloc de tinta amb la lletra de sota en paper**, com al camp d'una línia.
- **El dit posa el cursor allà on toca** (0.78.0, afinat a la 0.85.2): la fila pel `y` i la lletra pel `x`, mesurada amb
  la font, que és l'única cosa que sap com n'és d'ample una lletra. Un punt passat el final d'una fila és el final
  d'aquella fila; **un punt per sota de l'última lletra és el final de tot el text** —la fila que el dit ha trobat no té
  cap lletra i el cursor no pot quedar-se al mig de l'última línia, que no és l'altura que s'ha tocat—, i **una fila que
  hi és i és buida és una fila**: el cursor hi va, a l'altura del dit. I el sistema **pinta el cursor que ha mogut ell**:
  un dit sobre el text no és una tecla, i la caixa no té cap `on_change` que avisi l'app, o sigui que la pàgina es
  presenta sola amb `gld16` (que neteja i no fa cap flaix) i el cursor del lloc d'abans no es queda al vidre.
- **Retorn escriu un salt de línia i no acaba l'edició**, que és el que fa en un camp d'una línia (`on_enter`). El text
  arriba sencer a `on_change(self, text)` després de cada tecla, i **`box:rows()`** diu quantes files s'hi veuen, preguntat
  a la mateixa aritmètica del dibuix. **`box:lines()`** diu quantes files té el text sencer, que és el que una app vol
  per dir «fila 12 de 40» a la seva línia d'estat (0.88.0).
- **Un text que s'acaba en un salt de línia té una fila més** (0.108.0): el cursor d'una caixa de text pot ser **darrere
  de l'últim byte**, i si aquest byte és un `\n` el cursor és al començament d'una fila que encara no té cap lletra —
  l'estat de qualsevol document just després de l'enter que va obrir-ne l'última línia—. Abans aquesta fila no es
  comptava, el cursor del final no pertanyia a cap fila del recorregut i es pintava **a la primera**, sobre les
  paraules del document, mentre el text creixia a sota. `box:lines()` ho diu: `one\ntwo\n` són **tres** files.

#### La barra del desplaçament i el gest (0.88.0)

**Quan el text no cap a la caixa, el cantó dret és una barra**: una pista d'un píxel de tinta amb un polze a dins, tan
llarg com la part del text que es veu, que camina pel que queda de pista segons la primera fila que es mostra. Dues
coses i no tres: la pista diu quant text hi ha i el polze on és la persona. **El text no passa mai per sota de la barra**
—la finestra es mesura amb el lloc que queda, i això el que fa és partir les línies llargues una mica abans—, i una
caixa on el text hi cap no en té, de barra (docs/90).

- **`top` és la primera fila que es veu i `-1` vol dir «la que demani el cursor»**: amb `-1` la caixa es comporta com
  sempre, i una app que escriu un número mana sobre el cursor, que és el que fa que una barra moguda pel dit no torni a
  la fila del cursor a la pintada següent. La caixa **cedeix `top` als límits del text**: una app no ha de saber quantes
  files hi ha per moure la finestra.
- **El gest el registra l'app** amb `box.on_swipe = function(self, rows) end`. Sense aquesta funció la caixa no té cap
  gest i el dit hi posa el cursor com sempre: un swipe sobre una caixa que ningú no ha preparat no ha de fer res.
- **El sistema fa l'aritmètica i pinta**: un dit que recorre la caixa paga una fila cada catorze píxels (els que fa una
  fila, que és el que diu `box`), escriu el `top` nou, presenta la pàgina i llavors crida `on_swipe` amb les
  files que ha mogut —positives cap al final del text, negatives cap al principi—. Els píxels que no arriben a una fila
  es guarden per al moviment següent, o sigui que un dit lent no perd el que ha recorregut.
- **Mentre el dit camina es pinta amb `du` i el `gld16` es paga un sol cop, en aixecar el dit** (0.179.35): abans cada
  fila recorreguda costava un `gld16` —quatre-cents cinquanta mil·lisegons per pas, o sigui quatre segons i mig per un
  swipe de deu files, que es llegeix com una pàgina que no es mou—. Ara el camí posa les files amb la passada ràpida
  (cent vint mil·lisegons) i la neta arriba una vegada quan el dit marxa, que és quan el borrós no el mira ningú; i dos
  `du` no es demanen amb menys de seixanta mil·lisegons entre ells, perquè un dit ràpid travessa diverses files entre
  dues pintades del vidre i una cua de pintades sobreviu al gest (docs/50, docs/90).
- **Un toc i un swipe no es confonen**: amb el gest registrat, el cursor **no** es mou en baixar el dit —encara pot ser un
  swipe— i es posa al lloc tocat quan el dit deixa anar sense haver-se mogut més de dotze píxels. Un dit que ha caminat
  prou ja no deixa cursor encara que torni al punt de sortida.
- **El gest és de la pàgina i no del sistema**: el començament del dit, els píxels que falten i el cursor que espera es
  netegen quan la pàgina entra i quan marxa, o sigui que una app que s'acaba amb el dit a sobre no deixa cap gest a mitges
  a la que ve després —la pressa de la segona és una pressa nova—. El `top` que el sistema ha escrit tampoc no viatja:
  les caixes són de la pàgina (docs/30, docs/90).
- **El gest només arriba a la caixa que té el focus, i mentre el dit és a sobre** (0.113.0): a cada moviment el sistema
  pregunta dues coses al control —que tingui `focused` i que el dit caigui dins del rectangle de dibuix de la caixa— i,
  si una de les dues falla, el gest s'atura allà i les files que havia recorregut **es perden**: una finestra que salta
  quan el dit torna és pitjor que una que s'ha quedat quieta. Una app que dona el dial a un altre control des
  d'`on_swipe` no veu com la primera caixa segueix movent-se, i un dit que surt de la caixa no la continua desplaçant.
- **Una caixa que es deixa anar es queda sense gest** (0.113.0): `box:release()` —i el col·lector, quan ja no la té
  ningú— oblida el contacte, i el dit que encara és al vidre **no prem res** fins que s'aixeca: la caixa que l'app
  construeixi al mateix lloc no rep el swipe d'un contacte que va començar a la que s'ha anat. El teclat que escrivia en
  aquella caixa també es queda sense objectiu.
- **El `wrap` compta a tot arreu, i és el que fa que un document es desplaci de debò** (0.113.0): la barra —la pista, el
  polze— i el desplaçament del dit compten **les files que es veuen** i no els salts de línia del fitxer, o sigui que
  amb `wrap = true` un paràgraf llarg són tres files i la finestra baixa fins a l'última de les tres. El compte del nucli
  ja ho feia abans de la 0.113.0; el que hi havia era que cap prova no ho deia, i
  `test_the_bar_and_the_window_of_a_box_of_lines_count_the_rows_of_the_glass` ho mesura amb el polze de la barra i amb
  l'última finestra.
- **La caixa és una parada del dial** (0.116.0, i era només del dit des de la 0.85.2): una placa amb tecles i sense
  tàctil ha de poder arribar a un camp, i el dial hi cau amb el **cursor a dins i sense banda** —la banda és el que
  compra entrar-hi—. Per això `ui.focus(box)` també funciona des de la 0.116.0, i per això una pàgina que només té
  camps ja no és una parada perduda.

#### Entrar a una caixa: el centre i les dues tecles (0.116.0)

**El dial s'atura a la caixa i el cursor hi és; el centre hi entra i la banda puja.** És la mateixa forma que té un
slider amb el seu valor: el control que té el focus es deixa moure per les dues tecles del dial, i un camp de text no és
una excepció. Un cop dins,

- **una caixa d'una línia** es mou una **lletra** a cada tecla —endavant i enrere—, i una lletra és un punt de codi i no
  un byte: el accent de «el meu fitxer» no es pot partir;
- **una caixa de diverses línies** camina **la lletra i no la fila** (0.182.1): les dues tecles fan el mateix que a la
  caixa d'una línia, endavant i enrere pel text, i la finestra segueix el cursor;
- **amunt és la lletra següent i avall la d'abans, i esquerra i dreta fan el mateix** (0.182.1): és el revés del dial
  —que camina la pàgina amb `amunt` com el control d'abans— i és a posta, perquè dins una caixa les dues tecles són la
  línia que s'escriu i no el passeig (ho va demanar l'amo: *«per mi avall és esquerra, amunt dreta»*);
- **la finestra segueix el cursor**: `top` torna a `-1` quan el cursor es mou amb una tecla, el mateix que quan s'escriu
  una lletra, perquè un cursor que ha sortit de la caixa és una persona editant una fila que no veu;
- **l'app ho sent a `box.on_move(self, cursor)`**, que és on la línia de sota la pàgina diu la fila. El sistema ja ha
  escrit `cursor` i `top` i pinta la pàgina després del ganxo: l'app no ha de presentar.

**Fora de la caixa (o abans d'entrar-hi) les dues tecles són del dial**, que és el que fa que una pàgina amb camps es
pugui recórrer. El centre torna a sortir de la caixa, i el cursor s'hi queda: el focus i el cursor són la mateixa cosa.

#### Un slider es toca després d'entrar-hi (0.117.0)

**El slider no pren les fletxes pel sol fet de tenir el focus.** Al principi era així —el control que té el dial es
deixava moure—, i el resultat és que una pàgina amb un slider es quedava sense les tecles de caminar: les fletxes li
arribaven sempre i el número es movia quan la persona volia anar al control de baix. Ara **el focus és el focus**:

- amb el slider enfocat, amunt i avall **continuen canviant de focus**, com sempre;
- **el botó central l'entra** (`slider.editing` és cert dins), i llavors les dues tecles són el número, de `step` en
  `step`, amb `on_change(self, value)` a cada moviment;
- **el botó central en surt** i les tecles tornen al sistema per moure el focus. L'app sent la premsa del centre a les
  dues bandes per `on_click(self)`, o sigui que un slider amb un callback no perd res;
- el `editing` **s'apaga sol** quan el dial se'n va a un altre control: qui torna ha de dir «entrar» una altra vegada.

**Els controls amb un centre que ja vol dir alguna cosa no entren**: un menú, una targeta, un calendari, una graella i
una llista trien alguna cosa amb el botó central, i treure'ls-hi aquest significat seria canviar dues coses de cop. La
regla viu en una funció sola (`ui_enters_to_move`) perquè afegir-hi un control nou sigui una línia i es vegi què ha de
complir: no tenir cap acció pròpia al centre.

#### Les imatges dels moments, des d'una pàgina (0.183.0)

**`ui.splashes()` és la llista i `ui.splash(word)` la imatge**, i són les mateixes dues coses que el prompt diu amb
`splash` i `splash <word>`: la pàgina no copia la llista de moments, la llegeix, i un moment que el nucli guanyi demà
arriba a l'app sense tocar-ne una línia. La imatge es pinta **fora de la pàgina** —el panell sencer rentat amb un
`gc16`, el dibuix al mig a la seva mida, i la pàgina del voltant és la que el dibuix demana— i la vista de l'app no
canvia gens. Dues conseqüències que val la pena tenir escrites:

- **El camí de tornada és de l'app**, perquè el sistema no té res a repintar-hi: es dona la pàgina i es torna a fer
  (`screen:release()` i construir-la de nou), que és el que fa l'app `splash` del disc i el que fa l'editor amb les
  seves dues pantalles. Marcar els controls un a un amb `control:invalidate()` també hi és, però una pàgina que torna
  pot tornar amb un tros de menys (es va veure amb el títol de la pàgina de les imatges).
- **La barra del sistema torna amb la primera pàgina que es presenti**, no amb la imatge: una barra pintada mentre el
  dibuix és al vidre és una franja del sistema a sobre d'un dibuix.
- **I el toc que tria una fila no és el toc que torna la pàgina**: el gest d'un control el llegeix el control i no se'l
  queda, i el gest d'un toc arriba **al torn següent al del dit aixecat**, o sigui que l'app l'ha de pair abans de
  començar a mirar gestos. L'app `splash` ho fa amb un bucle curt després de pintar la imatge.

```lua
local words = ui.splashes()
local ok, why = ui.splash(words[1])      -- el primer moment de la llista
if not ok then console.print('splash: ' .. tostring(why)) end
```

#### Un camp que es llegeix i no s'escriu (0.116.0)

**`box.readonly = true` és una propietat del control i no una manera de dir-ho amb una altra**: la caixa **mai** aixeca
el teclat, ni amb el dit ni entrant-hi amb el centre, i **el cursor hi és igualment** —una pàgina que es llegeix és un
lloc on una persona és, i la línia de sota diu on—. Abans d'aquesta versió, una app ho havia de dir amb
`keyboard = false` i s'emportava el bloc amb el teclat (és el que feia l'editor). Les dues caixes, la d'una línia i la
de diverses, porten el camp.

**Com es fa, en quatre línies.** Un full de text que es llegeix i es desplaça —el que abans es deia amb `keyboard = false`—:

```lua
local sheet = ui.textbox_multiline(w, h)
sheet.text = text
sheet.readonly = true                        -- la banda no puja mai; el cursor s'hi queda
sheet.caret = false                         -- una pàgina que es llegeix no fa parpellejar cap bloc
sheet.framed = false                        -- el paper de la pàgina arriba fins a la vora
sheet.on_swipe = function(self, rows) end    -- i el dit la desplaça (docs/90)
```

I una caixa on s'escriu **no diu res**: `keyboard` només tria l'alfabet (`'alpha'` o `'numeric'`) i la banda la posa el
sistema quan el dit hi cau. **`keyboard = false` no és cap manera de fer-ho** des de la 0.189.118: es llegeix com `'alpha'`
i, si el que es vol és que no s'hi pugui escriure, el camp és `readonly`.

**I `box.framed = false` treu la vora.** El control pinta la vora en `border` i l'interior en `background`, o sigui que
un marc del color de dins no és cap marc: la bandera dona el segon com a primer i el paper de la pàgina arriba fins a la
vora del control, que és el que vol un document que és tota la pàgina. És una bandera i no un quart color perquè el que
una app vol dir és «sense vora».

```lua
local box = ui.textbox_multiline(500, 300)
box:place(24, 80)
box.scale = 2
box.wrap = true
box.text = 'Notes\n\nThe enter key starts a new line here.'
box.cursor = 0
console.print('rows ' .. box:rows() .. ' of ' .. box:lines())
-- The finger scrolls the box and the bar says where in the text it is; written here, that is a setting of the page.
box.on_swipe = function(self, rows) console.print('moved ' .. rows .. ' to ' .. tostring(self.top)) end
local kb = ui.keyboard()
kb.target = box
kb:show('alpha')
box.on_change = function(self, text) saved = text end
ui.present()
```

### `ui.selector`: el camp que s'escull (0.79.0)

**La pregunta en el to `dim` i petit a l'esquerra, la resposta en tinta a la dreta, i una columna amb una fletxa a la vora
dreta: aquesta columna és la porta.** Un valor d'un conjunt conegut no vol un teclat: escriure una data i una hora
senceres en aquest vidre baixa la vista a 581 px, els dígits són petits i un dígit equivocat és un valor que sembla
correcte.

- **La llista no és al control**: el camp és una porta, i el dit o el centre disparen **`on_open(self)`**, on l'app posa un
  **`ui.picker`** (0.189.102, el desplegable d'una tria, més avall), un `ui.menu` o un `ui.list`. El sistema no pot guardar una
  taula que no és seva, i l'app ja la té.
- **I la targeta s'obre al torn següent, no dins del ganxo** (0.189.171, i és el que fa el `Clock` des de la 0.189.102): el
  sistema escriu el camp **després** del ganxo —és ell qui hi posa el to de «obert», que és `choosing`— i una targeta posada
  allà s'hi queda a sota, amb la fila del camp estampada a sobre. El camp deixa el desig i el bucle de l'app l'obre quan el
  dit ja és fora.
- **El cercle va a la targeta** (`ui.focus(card)`): mentre és al vidre és l'únic lloc on paren el dial i els dits, i el camp
  de sota no respon res. Quan la targeta marxa, el cercle torna sol.
- **El valor buit és un estat de debò**: `index = 0` i el camp dibuixa `empty` —el que l'app digui en la seva llengua— allà on
  aniria el valor. Un camp que sempre té valor menteix sobre què s'ha decidit.
- **Obert, el camp continua sent paper**: només la columna de la fletxa s'inverteix. Un camp que es torna negre de cap a
  cap es llegeix com que tota la pàgina s'ha apagat.
- **Dos tons i dues mides**: la pregunta és petita i grisa i la resposta és cos i tinta, i no un tercer color, que és el que
  manté el control servible amb un repàs `Du`.
- Qui escriu `index` és l'app (dins del `on_pick` del seu menú) i **qui apaga `choosing` també**: el control dibuixa i prou.

```lua
local hour = ui.selector(480, 56)
hour:place(24, 90)
hour.label = 'Hour'
hour.items = { '08', '09', '10' }
hour.empty = '-'

-- **El desig, i el bucle el fa**: obrir la targeta dins del ganxo és obrir-la dins del toc que la demana.
local wanted = nil
hour.on_open = function(self)
  wanted = function()
    local card = ui.picker(480, 400)        -- la targeta del sistema, que és el desplegable
    card.title = self.label
    card.items = self.items
    card.index = self.index                 -- 1..n, i 0 = cap triat
    card.on_pick = function(that, index)
      self.index = index
      self.choosing = false
      card:release()
      ui.present()
    end
    card:place(24, 82)
    ui.focus(card)                          -- el cercle és de la targeta mentre és al vidre
    ui.present()
  end
end

while true do
  if wanted ~= nil then
    local doing = wanted
    wanted = nil
    sys.delay(300):await()                  -- el sistema acaba d'escriure el camp després del ganxo
    doing()
  end
  sys.delay(120):await()
end
```

### `ui.picker`: el desplegable d'un camp (0.189.102)

**Una targeta sobre la pàgina amb el nom del camp, els valors d'una pàgina i dues claus al peu que la giren**: és el
`OptionPicker` del projecte del paper —«un desplegable que et mostr un modal amb els minuts/hores/dies i dos botons per anar
endavant i endarrere»— i existeix perquè una llista de seixanta minuts no es pot pintar a mà des d'una app sense tornar a
inventar el control.

- **Les files i les columnes són del sistema**: **les columnes les diu l'amplada del text més llarg** (seixanta segons són
  quatre columnes; «September» es queda la targeta sencera) i **una fila no és mai més baixa que el terra d'un dit** (52 px).
  L'app no mesura res.
- **Els camps**: `title` (el nom del camp), `items` (les paraules, o taules amb `label`), `index` (**la triada, 1..n, i 0 =
  cap**, el mateix contracte que el camp de dalt), `page` (**1..n, i 0 = la pàgina del valor triat**), `color`, `dim`,
  `background` i `scale`.
- **El peu només hi és si hi ha més d'una pàgina**: la clau de l'esquerra i la de la dreta tenen 52 px de costat i entre elles
  hi ha el paginador del sistema, que és el mateix dibuix que el d'una llista.
- **El dit i el dial són del sistema**: una fila tria (`on_pick(self, index)` amb el valor sencer de la llista), una clau del
  peu **gira la pàgina i no tria res**, el centre tria el valor on és la banda de tinta, i les dues fletxes del dial caminen
  els valors **travessant pàgines** (la targeta es torna a posar a la pàgina del valor triat).
- **El dit que camina de costat gira la targeta** (0.189.107, l'amo: *«El paginador del desplegable … no respon al drag, si al
  focus amb els botons gpio»*): una targeta és una llista de valors per pàgines i el gest és el de la llista —**dreta enrere i
  esquerra endavant**, un pèl de deriva perdonat—, el contacte es gasta (l'aixecar el dit no tria el valor on és) i als dos
  caps no hi ha pàgina i el gest se'l queda un altre. Les dues claus del peu i les fletxes del dial són les altres dues
  maneres, per a una mà que no és al vidre.
- **És una targeta**: mentre és a sobre, el dit i el dial són seus i la pàgina de sota no respon. Tancar-la és de l'app, com la
  d'un `ui.menu`; **i la sortida sense triar és un toc fora de la targeta** —que l'app llegeix de `touch.gesture()` i no de
  `touch.read()`, perquè una targeta del sistema és l'amo dels dits que hi cauen i la pàgina no en llegeix cap—.

```lua
card = ui.picker(516, 817)
card.title = 'Day'
card.items = days
card.index = daySel.index
card.on_pick = function(self, index)
  wanted = function()                     -- llegeix, tanca i llavors fa
    card:release()
    card = nil
    daySel.index = index
    ui.present()
  end
end
card:place(12, 83)
ui.present()
```

### `ui.notification_bar`: la banda dels avisos (0.80.0)

Una targeta d'una punta a l'altra per cada avís, amb títol, text i creu, **apilades cap amunt amb la més nova a baix**: és
la que queda més a prop del dit i la que marxa primer.

- **Tres com a molt al vidre, i el que no hi cap no es perd**: la banda ho diu amb un **`+N`** a sobre. Un avís que
  desapareix sense dir-ho és un avís que algú ha perdut.
- **La creu descarta pel camí d'entrada** (fer fora és una ordre i no un estat de prémer) i **la resta de la targeta obre
  pel camí de sortida**, com qualsevol altra tria del sistema. La creu sap quin avís és: `on_close(self, item)`.
- **El centre descarta la més nova**, perquè un avís que una placa sense tàctil no pot fer fora és un avís que es queda per
  sempre.
- **La llista d'avisos és de l'app**: el control els pinta i no els guarda. `table.remove(band.items, item)` i tornar a
  donar la taula és tot el que cal.

```lua
local band = ui.notification_bar(540, 240)
band:place(0, 672)
band.items = { { title = 'Battery', text = 'low' },
               { title = 'Saved', text = 'your note' } }
band.on_close = function(self, item)
  table.remove(band.items, item)
  band.items = band.items
  ui.present()
end
ui.present()
```

### `ui.icon_grid`: la graella de cel·les (0.81.0)

**Una icona amb el nom a sota, en pàgines.** És el control d'un menú de coses: **la marca de la caixa és el que es reconeix
d'un cop d'ull i el nom és el que ho confirma**, i per això un menú d'apps és una graella i no una llista.

- **La pàgina segueix el cursor**: l'app dona la llista sencera (**64 cel·les com a molt**) i **no gira mai una pàgina**; el peu
  diu on és (`2 / 3`) en el to `dim`, i el repàs és el mateix d'una llista.
- **I el sostre és el que el disc cap** (1.1.43): `ui.icon_grid` rep la llista sencera, o sigui que `kMaxGridItems` és el
  nombre d'apps que un llançador pot ensenyar. Era quaranta-vuit i el disc en va tenir cinquanta-cinc: el que l'amo va veure
  va ser **un llançador en blanc** (*«es penja l'app»*). Ara són **seixanta-quatre** i hi ha un cas, `test_the_ceiling_of_the_grid_holds_every_app_of_the_disc`,
  que **compta les apps d'`apps/index.txt`** i demana que el sostre les aguanti totes: la cinquant-sisena no la troba ningú
  sense que el cas digui que el número s'ha de moure (docs/40, docs/75, docs/90).
- **I el sostre és del control i no una atenció de l'app** (1.1.40): `icon_grid_cells` indexa una taula de mesures de
  `kMaxGridItems` i era l'única de les seves funcions que no hi acotava el número, o sigui que **una graella de quaranta-nou
  cel·les escrivia fora de la taula** i el comptador de la pàgina que hi havia a sobre quedava a zero: **cap cel·la es
  col·locava** i el llançador d'una placa amb més de quaranta-vuit apps sortia **en blanc**. Va ser el dia que dues apps més
  al disc —`contacts` i `energy`, que fins llavors quedava refusada— el van passar (l'amo: *«es penja l'app»*). El sostre és
  ara **seixanta-quatre** i el número s'acota al principi de la funció, que és el lloc on no es pot oblidar (docs/75, docs/90).
- **Dos senyals com al calendari**: la cel·la `marked` s'**inverteix** (la caixa de la icona passa a tinta i la marca a
  paper) i la cel·la on és el dial porta **l'anella** dins de la cel·la.
- **El nom es queda en tinta encara que la cel·la estigui triada**: seu sobre el paper de la pàgina i no dins de la caixa de
  la icona, i per tant no segueix la inversió. Una cel·la triada amb el nom en paper sobre paper seria un nom invisible.
- **La icona és una caixa amb una paraula curta a dins** (`mark`): aquest nucli no té cap mapa de bits propi —una taula de
  bytes per icona és una cosa que ningú no pot comprovar llegint-la— i una app que vulgui una imatge de debò ja té
  `ui.image` en un canvas seu.
- **Les fletxes caminen les cel·les** i al primer i a l'últim la tecla torna al recorregut del dial; el centre i el dit trien
  amb `on_pick(self, index)`. **Un dit tria la cel·la que prem**, no la que tenia l'anella.
- **`columns = 0`** deixa que el control decideixi les columnes per l'amplada, amb noranta-sis píxels com a cel·la més estreta:
  dues meitats d'un objectiu no són dues coses que es puguin prémer.
- **Moure l'anella costa dues cel·les i no la pàgina** (0.177.3): quan el dial camina dins la graella, quan el recorregut
  li dona el focus i quan l'hi treu, l'únic que canvia és l'anella, i el que s'ha de pintar és el rectangle que ocupen la
  cel·la que deixa i la que entra —les dues senceres, perquè el paper de la graella tapa l'aire del mig—. Una cel·la que
  salta de pàgina sí que és el control sencer: les cel·les es tornen a col·locar i el peu diu un altre número. I en una
  graella de controls de l'app (`ui.grid_entry`) no s'ha de pintar **res**: cada cel·la pinta la seva anella ella mateixa,
  i una app que invalidés la graella a cada canvi de focus estava pintant les nou icones per una anella.

```lua
local grid = ui.icon_grid(500, 400)
grid:place(20, 60)
grid.items = {
  { label = 'Notes', mark = 'N' }, { label = 'Clock', mark = 'C' },
  { label = 'Files', mark = 'F' }, { label = 'Paint', mark = 'P' },
}
grid.marked = 1
grid.on_pick = function(self, index) console.print('cell ' .. index) end
ui.present()
```

#### L'alçada d'una cel·la és la del seu nom (0.200.67)

**Una graella no té una alçada de cel·la: en té una per cel·la.** Una fila és tan alta com la cel·la més alta que hi
ha, i **les pàgines es compten caminant les files i no multiplicant** (`columns × rows` era el compte d'abans): una
cel·la pot fer dues línies de nom i la del costat una, i llavors la pàgina no té ni un nombre fix de files ni un nombre
fix de cel·les. El pintor, el dit, el swipe i l'anella llegeixen **el mateix passeig**, o sigui que la cel·la que es
pinta és la que es prem i la pàgina que diu el peu és la que es gira.

Qui diu l'alçada és l'app, i per això hi ha dues portes:

- **Una cel·la de l'app** (`ui.grid_entry(w, h)`): **l'`h` és l'alçada que vol la cel·la**, i la graella li dona
  exactament aquesta. L'app és qui mesura el que hi posa:
  ```lua
  local name_h = ui.wrap_height(title, name_w, scale, 0)   -- tot el nom, sense retallar
  local cell = ui.grid_entry(cell_w, kIcon + 8 + name_h + 8)
  local name = ui.label(name_w, name_h)
  name.lines = 0
  name:place(kPad, kIcon + 8)
  cell:add(name)
  ```
- **Una cel·la del nucli** (`grid.items`): `grid.lines` és el sostre, `0` és el text sencer, i la graella mesura cada
  nom amb el mateix trencament que dibuixa el label. El nom es parteix amb `...` a l'última línia quan el sostre el
  talla.

**El que costa** és espai: al Paper, amb dues columnes i noms de 33 píxels, la pàgina passa de **14 cel·les a 12** quan
els noms fan dues línies, i el peu diu una pàgina més. És el preu de no tallar cap nom, i qui no el vol deixa `lines`
a u i té el comportament de sempre.

## El que costa, contat a la porta

**`stats` no és una línia de log i no porta etiquetes**: és una taula, i la llegeix una persona. Les
columnes són fixes i alineades (`meter`, `calls`, `total`, `mean`, `last call`) i cada temps va en
l'escala que es llegeix.

**Cada crida que arriba a un dispositiu es conta i es cronometra**, i també el moment en què es va fer
l'última. No és un registre de depuració que s'encén: és una taula fixa que sempre hi és i que el prompt
ensenya amb `stats` (docs/30, docs/50, docs/75). I **cada fila hi és encara que no s'hagi cridat mai**: un
zero és una mesura —vol dir que aquell aparell no ha rebut ni una petició des de l'últim `stats reset`— i les
quatre columnes de temps d'una fila sense crides són un guió, perquè no hi ha cap crida de la qual parlar. El
que **no** hi és és el que aquest build i aquesta placa no tenen: un ATOM no té fila de vidre i la Paper no
la té de llum (docs/50, docs/85).

```
lunok> stats
meter           calls      total       mean        min        max       last
boot                1    108.2ms    108.2ms    108.2ms    108.2ms    108.0ms
flash.read         36     83.5ms      2.3ms      2.1ms      4.0ms      2.16s
flash.list          3    136.4ms     45.4ms      2.4ms     80.0ms      2.15s
flash.stat         71      517us        7us        2us       24us      2.15s
sd.read             0        0us          -          -          -          -
glass.flush         4        2us        0us        0us        1us      3.20s
touch.read          2      1.7ms      866us      860us      872us      3.20s
clock.now           1        0us        0us        0us        0us      3.20s
clock.mono          9        3us        0us        0us        1us      4.20s
clock.wake          0        0us          -          -          -          -
keys.read           4        1us        0us        0us        1us      4.20s
kv.get              1       45us       45us       45us       45us        0us
kernel.loop         4      4.00s      1.00s      1.00s      1.00s      4.20s
lua.run             1     40.1ms     40.1ms     40.1ms     40.1ms      2.20s
lua.own             1        6us        6us        6us        6us      2.20s
psram.alloc         3       31us       10us        0us       25us      2.16s
power.battery       0        0us          -          -          -          -
env.read            0        0us          -          -          -          -
lua.call            2     40.3ms     20.1ms      177us     40.1ms      2.20s
layers: 1 calls into the system, 40.1ms in them
turns 4, kernel 4.00s of 4.33s up, idle 334.3ms
lua 40.1ms: 19us the app's own code (the rest is calls into it)
doors 220.5ms (5.0 % of the uptime)
```

**Què hi ha a la taula, i què no.** Hi és tot el que es pot comptar a la porta:

| Grup | Files |
|---|---|
| Arrencada | `boot` — el sistema des del primer byte fins al prompt |
| Disc | **cinc unitats × quatre portes**: `flash.*`, `sd.*`, `nvs.*`, `rtc.*`, `fram.*`, cadascuna amb `.read`, `.write`, `.list`, `.stat` |
| Vidre | `glass.flush` (totes les pintades), `glass.gc16` (les que netegen), `glass.idle` |
| Tàctil | `touch.read` |
| Rellotge | `clock.now`, `clock.mono`, `clock.wake` |
| Tecles | `keys.read` |
| Ajustos | `kv.get`, `kv.set` |
| Nucli i intèrpret | `kernel.loop`, `lua.run`, `lua.own`, `lua.call` |
| Memòria extra | `psram.alloc`, `psram.free` |
| Energia | `power.battery`, `power.sleep`, `power.cpu` |
| Llum | `led.show` |
| Sensors | `imu.read`, `env.read` |
| Ràdio | `net.wifi`, `net.http`, `net.ntp` |

**La llista és la d'aquest build i aquesta placa**: `sd.*` i `fram.*` només hi són on hi ha la ranura i el
xip, `glass.*` i `touch.read` només a la Paper, `led.show` només als ATOM, `imu.read` només al Matrix,
`env.read` i `power.battery` a la Paper, `net.*` quan el build porta ràdio i `psram.*` quan la placa té
memòria extra. I **cada fila que hi és surt sempre**, amb zero si no s'ha cridat: una fila que falta és una
fila que no existeix en aquesta placa, i una fila a zero és una fila que existeix i no s'ha fet servir.

- **Cada temps va en l'escala que es llegeix** —`845us`, `12.3ms`, `1.98s`, `3m07s`, `1h23m`— i mai en un
  compte de mil·lisegons que s'hagi de dividir al cap. Sense espais, perquè la taula ha de capir en
  vuitanta columnes amb sis columnes de números.
- **Les tres xifres d'una fila**: quantes vegades, quant de temps en total (i la mitjana), i **quan va
  ser l'última**, comptat des de l'últim `stats reset` i no des de l'encesa: un número absolut d'una
  placa que fa hores que està encesa no el llegeix ningú. I **el mínim i el màxim d'una sola crida**,
  perquè una mitjana de dos mil·lisegons pot ser una crida de quatre i mil d'un: són dos problemes
  diferents i la mitjana els amaga.
- **Una porta i una unitat, un comptador.** El sistema de fitxers té una fila per unitat i per porta
  perquè una targeta i una flash no costen el mateix i un sol número amagaria el que importa (docs/70).
  I el rellotge també: el **comptador monòton** (`clock.mono`) és una lectura del xip RTC com l'hora, i
  el botó, la llum i la ràdio el demanen cada torn.
- **`lua.call` és cada crida d'una app a l'API** —`fs.read`, `ui.rect`, `sys.delay`, totes— amb el ganxo
  del propi intèrpret i sense un tanc per funció: l'ATOM dona 64 KB a una app i els tancs en menjarien
  cinc. I com que l'intèrpret es fa de nou a cada app, la fila **`app <id>`** dona la diferència des que
  la seva va arrencar — això és el «per app».
- **I una crida que torna una promesa es mesura fins que la promesa es resol**, no fins que la crida
  torna. `sys.delay(50)` torna de seguida i no costa els vuit microsegons de la trucada: costa els
  **cinquanta mil·lisegons** que l'app va esperar. Mesurat a l'emulador: `lua.call 2 51.1ms` i
  `probe: 1 calls into the system, 50.8ms in them`.
- **El compte és complet, i res no es conta dues vegades.** Les tres línies del final ho diuen:
  - `turns N, kernel X of Y up, idle Z` — els torns del nucli, el que hi ha costat, i el que queda de
    vida sense el nucli donant voltes.
  - `lua R: O the app's own code` — el torn de l'app sencer, i la part que és codi seu (la resta són
    crides al sistema).
  - `doors D (P % of the uptime)` — la suma de les portes. **Els medidors que en contenen d'altres**
    (`boot`, `kernel.loop`, `lua.run`, `lua.own`, `lua.call`) **no entren a la suma**, o el mateix
    microsegon es comptaria tres vegades i el total passaria del cent per cent (va passar: 138 %).
- **La vida del sistema es compta des de l'arrencada** (el rellotge dels comptadors comença amb el
  `boot`) **o des de l'últim `stats reset`**. `stats reset` posa la taula i el rellotge a zero: la
  mesura és d'una tirada i no d'una vida.
- **El que encara no hi és**: el pic de memòria d'una crida i el repartiment de les pintades per cada
  mode (avui només `gc16` té fila pròpia).

## El log

**Totes les línies del sistema tenen la mateixa forma**, les escrigui el nucli o un conductor:

```
[I][CFG] /cfg on littlefs (asked for littlefs)
[I][VFS] 9 mounts
[I][BOOT] board=m5stack-paper caps=14/19
[I][UI] view 540x912 at 0,48, 246240 bytes of canvas
[W][I2C] read of 5d failed (ESP_FAIL)
```

- **`[nivell][etiqueta] missatge`**: el nivell és una lletra (`D`, `I`, `W`, `E`) i l'etiqueta és el
  conductor o la part del sistema que parla —`PANEL`, `TOUCH`, `SD`, `I2C`, `WIFI`, `POWER`, `FS`,
  `VFS`, `APPS`, `UI`, `METER`…—. Una línia sense etiqueta no existeix, amb la sola excepció de les frases
  fetes per a una persona que diu el punt següent.
- **El registre no es copia al cable** (0.190.185, l'amo: *«fes que el log no s'envii al serie. per això está la
  comanda log»*): al port sèrie les línies del sistema són soroll al mig del que una persona escriu, o sigui que el
  mirall només s'obre sol on la consola és un emulador o el vidre, i al cable es demana —`log` aboca el **cercle de
  2 KB** i `log follow` el fa córrer fins que es prem Control+C o un sol Escape—. Una línia `[E]` hi passa sempre i
  fora de torn: la placa que no arriba a pintar el prompt no té cap `log` per demanar-li res (docs/50, docs/85).
  **I l'arrencada és l'excepció** (0.190.292, l'amo: *«el codi del M5 no ho te!»*): les quatre línies de la pila
  (`[I][STACK] …`) surten al cable encara que el mirall sigui tancat, perquè diuen un moment que passa una vegada i,
  quan una persona arriba a escriure `log`, el cercle de dos kilobytes ja les ha tirades fora. Passen per
  `log_bootf`, que les deixa al cercle com totes i al cable si el mirall no l'hi ha dutes ell (docs/75).
- **Els conductors no depenen del nucli i no poden cridar-lo**: formategen la línia i la donen a un *sink* que el
  nucli instal·la, i per això la línia d'un conductor acaba al mateix cercle que les altres (docs/50, docs/85).
- **Una línia diu números**: quants bytes, quants mil·lisegons, quina adreça. Una frase sense cap número
  és una línia que no serveix per a res quan la placa és a la mà.
- **el port sèrie, quan en rep, és una còpia del cercle i no una segona sortida** (0.179.55): tot el que surt pel port
  del sistema és al cercle, i `log` ho torna a ensenyar. Les línies que es van escriure directament al port
  i no al cercle —les tres pulsacions i el son— hi van passar amb `log_say`, que les desava **amb les seves paraules**; i des de la
  0.190.289 hi passen **amb etiqueta** (`[I][BUTTON]`, `[I][POWER]`), perquè una línia sense la forma de les altres no es pot grepejar
  amb elles (l'amo: *«També hi ha alguns missatges al log que no estàn en el format del sistema»*). Són frases per a una
  persona i no fitxes, i per això no porten `[nivell][etiqueta]`. Són l'única excepció a la forma, i no una
  segona mena de log.
- **qui no passa pel cercle és la shell i les apps**: el prompt i el que una app escriu amb `console.print`
  van al port (o a la seva sessió) i no al log, perquè són l'usuari del port i no el sistema (docs/40).

Les tres maneres de mirar-lo, totes al prompt:

| Comanda | Què fa |
|---|---|
| `log` | Aboca el cercle i torna |
| `log follow` | El cercle **en directe**: la línia surt quan s'escriu. El teclat és del registre fins que es prem **Control+C** o **un sol Escape** —llavors torna el prompt— i el que s'hi escrigui mentrestant no és cap línia de comanda |
| `verbose on` / `verbose off` | Deixa el mirall obert o tancat **per sempre**, que és el que `log follow` fa per una estona |

El mirall es queda com el deixa `verbose`, i un `logout` el torna al que és la consola: obert a l'emulador i al
vidre, tancat al cable (docs/60).

## `touch`

El vidre de la placa: el GT911 de la Paper (docs/50). Tres crides i cap promesa, i és una decisió: un
dit és un **estat que es llegeix en un bucle**, no una cosa que una app espera, i una app que espera un
toc és una app que no fa res més.

| Crida | Torna | Notes |
|---|---|---|
| `touch.caps()` | `{points, width, height}` | Quants dits alhora i **la mida de la vista de l'app**, que és el marc en què compten les coordenades (`ui.caps()` diu el mateix) |
| `touch.read()` | taula de `{id, x, y, size}` | Els dits que hi ha **ara**, de la darrera lectura del nucli (el nucli pregunta al xip a cada torn). Taula buida quan no toca ningú, no `nil`, perquè un bucle la pugui recórrer sense preguntar |
| **`!!lua <codi>`** (línia de la consola d'una app) | — | **El control remot d'una app que té la consola** (0.200.5): quan una app s'obre amb el dit o amb `run <id>`, és ella qui llegeix les línies i el prompt no en veu cap; una línia que comença per `!!lua ` la llegeix **el sistema** i el que hi ha darrere es compila al torn següent dins la VM de l'app, amb les mateixes funcions que `lua --attach` (`ui.tree`, `ui.tap`, `ui.poke`, `ui.swipe`, `ui.key`). `!!exit` continua tancant l'app, i un chunk que falla diu el motiu i deixa l'app viva (docs/30, docs/90) |
| `touch.feed(kind, [x, y, dx, dy])` | `true` o `nil, error` | **Un gest que no ve del vidre** (0.200.5): el posa a la mateixa cua que els dits del xip, amb el mateix ordre i la mateixa lectura per `touch.gesture()`, i no toca ni el vidre ni els comptadors. Els noms són els de sempre (`tap`, `drag`, `double`…) i el gest és d'un dit i no cau a la barra. És el que fa `ui.swipe` (docs/30) |
| `touch.gesture()` | `{kind, x, y, dx, dy, spread, held_ms, fingers}` o `nil` | L'últim gest, i **es pren una vegada**: preguntar-ho dues vegades no el repeteix. Els `kind` són `tap`, `double`, `triple`, `drag` i `pinch` |
| `touch.pinch_close([on])` | booleà o `nil, error` | **De qui és el pessic de tancar** (1.1.28, l'amo: *«pots afegir dos gestos al mapa? pinch in i out, per fer zoom in zoom out»*): sense argument diu si el pessic de gran a petit tanca l'app; amb `false` el gest queda a la cua de la pàgina (`touch.gesture()` el dona com un `pinch` amb el seu `spread`) i el sistema no tanca res, i amb `true` torna a ser seu. Sempre torna el que hi ha ara. **És el mateix tracte que `touch.triple_tap_close`**: el gest és del sistema perquè vol dir «surt» a qualsevol pàgina, però una pàgina que en fa una altra cosa —un mapa que fa zoom— el pot demanar, i **el vidre el torna quan l'app s'acaba** (`ui::give_back_the_glass`), o sigui que cap pàgina no deixa la placa sense la seva manera de sortir. El llindar del sistema són seixanta píxels de tornada; el gest de la pàgina no en té cap (docs/30, docs/50) |
| `touch.triple_tap_close([on])` | booleà o `nil, error` | **De qui són els tres tocs del vidre** (0.190.254, l'amo: *«Desactiva els 3 tocs sobre el Tetris, l'Snake i qualsevol joc que no el tingui desactivat»*): sense argument diu si els tres tocs tanquen l'app; amb `false` el gest queda a la cua de la pàgina (`touch.gesture()` el dona com un `triple`) i el sistema no tanca res, i amb `true` torna a ser seu. Sempre torna el que hi ha ara. **És el mateix gest que `admin.triple_tap_close`, sense el paquet d'administrador**: un joc que llegeix cada toc no pot tenir el sistema tancant-li la partida al tercer, i donar-li `admin` sencer per això seria donar-li `uninstall`. Les tres premsades de la tecla del mig són un altre camí i no les toca ningú, i quan l'app s'acaba el sistema recupera els tres tocs sol (`ui::give_back_the_glass`). **I no és cosa només de jocs** (0.190.266): el ratolí de *bt HID* també els demana per a ell, perquè a l'altre cap de l'enllaç **un toc és un clic** i el tercer no pot ser el sistema tancant la pàgina amb el telèfon ja aparellat |

- **Un fotograma que no ha arribat no és un dit que s'aixeca** (3/11). El xip entrega el fotograma
  d'un escaneig **una vegada** i el driver se'l queda, o sigui que qui pregunta més de pressa que el
  vidre llegeix «no hi ha ningú» entre dos fotogrames del mateix dit. El nucli llegia aquests buits com
  un aixecament: **un sol toc en una targeta triava dues opcions**, un botó aguantat es deixava anar
  sol, i el gest sortia com una fila de tocs. Ara el fotograma que no arriba **manté el que hi havia**
  fins que el vidre calla un escaneig sencer (30 ms, tres dels deu del xip); el gir del fotograma es fa
  només quan n'arriba un de nou, perquè es fa sobre el mateix buffer i girar-ne un de guardat el girava
  un cop per torn (el punt anava marxant sol).

- **Els gestos els fa el sistema, no el xip.** El GT911 té gestos propis i ni el driver de M5 ni el
d'Espressif els llegeixen. Aquí són **formes del flux de punts**: `tap` (cau i s'aixeca en menys de
400 ms sense moure's més de 20 px), `double` i `triple` (dos i tres tocs seguits, amb 350 ms entre un
i el següent), `long` (aguantat un segon, dit quan es creua el llindar i no en aixecar-se), `drag`
(**amb un dit o amb dos**, i `fingers` ho diu: dos dits que es mouen junts són un pan, amb `dx`/`dy`
del punt del mig), `two` (el segon dit arriba, amb el punt del mig) i `pinch` (els dos dits s'han
apropat o separat: `spread` és quants píxels, positiu cap enfora). Volen dir el mateix a qualsevol
vidre i es poden provar al PC (docs/85).
- **Un toc es diu 350 ms després de llevar el dit**, i és el preu de `double` i `triple`: fins que la
  finestra no es tanca, un toc no se sap si és sol. L'altra manera —dir-lo de seguida i després
  esmenar-lo— faria que cada app desfés el que ja havia fet amb el primer toc. El `triple` sí que surt
  de seguida, perquè no hi ha res més llarg que tres.
- **El nucli decideix abans que la pàgina senti res** (0.189.0, l'amo: *«fes un mètode per retardar
  els events que s'envien als UIControl. Si es decideix que és un gest no s'envien mai els events i
  s'envia el gest»*). Mentre el dit és a sobre, els controls **no reben cap fotograma**: el contacte
  es guarda i, quan el dit marxa, el nucli diu **una sola cosa** —la premuda i el relleu d'un toc, o
  **un gest** (`ui_gesture`) amb el punt on va caure i el viatge del contacte sencer—. Per a un gest:
  una `ui.list` o una `ui.icon_grid` giren **una** pàgina (el viatge sencer, el costat i prou, i cap
  gir si el contacte no va de costat —**la dreta és la pàgina anterior i l'esquerra la següent**—), una caixa de diverses línies amb `on_swipe` mou la seva
  finestra pels rengles que el dit ha caminat, i **una fila, un botó o una targeta no reben res**: ni
  tinta, ni focus, ni clic. **Quiet i sense creuar el segon és un toc**, encara que duri vuit-cents
  mil·lisegons; passat el llindar ja és un `long`, i un gest que no és un toc no activa res. Un
  contacte que ha caminat **no és mai una premuda**: `kernel::touch::last_contact()` diu què se n'ha
  dit a la pàgina (`kNothing`, `kAPress` o `kAGesture`), amb el punt, el viatge, els fotogrames i el
  temps.
- **I una app només sent els contactes que comencen quan ja hi és** (0.189.100, l'amo: *«en tornar al
  Home se m'han obert apps totes soles … em dona la sensació que no gestionem bé els events tàctils …
  és simplement que un event de la vista anterior arriba a la vista nova (actual)?»* — i ho era, per
  tres camins). **El primer**: el clic d'un control es lliura en aixecar el dit i **al punt on va
  caure**, i es lliurava a la pàgina que hi hagués en aquell moment —un dit que era al vidre quan
  l'app va canviar clicava el control de la pàgina nova que hi hagués sota aquell píxel, i a un
  llançador això és **la cel·la que hi hagués allà, i una cel·la obre una app**: una app que s'obre
  tota sola—. **El segon**: la cua de gestos sobrevivia al canvi d'app, i com que un toc es diu
  **tres-cents cinquanta mil·lisegons després** de llevar el dit, el toc de la pàgina anterior
  arribava a una app que no existia quan va passar (i el segon toc d'un `double` que comptava la
  pàgina anterior no era el primer d'un `double` d'aquesta). El nucli ho esborra quan una app se'n va
  i quan n'arriba una altra (`kernel::touch::forget_the_page_before`): la cua, la finestra dels tocs
  i el parell de dits, i **el dit que hi ha al vidre passa a ser de ningú fins que s'aixequi** —no és
  una premuda, no és un `tap` i no posa res a la cua—. **I hi ha un tercer camí, que és el que passa
  quan la pàgina triga a arribar**: el xip escombra sol i **guarda el marc de l'últim escombrat que
  va trobar algú fins que una lectura se l'emporta**, i el nucli no gira mentre una app es llegeix i
  es compila, o sigui que un toc fet sobre un vidre buit es lliura **després** que la pàgina hi sigui
  i clicava la cel·la del llançador que hi hagués sota el dit. Per això la pàgina nova **ha de veure
  el vidre buit abans que res sigui seu**: el primer contacte que es llegeixi després del canvi no és
  d'ella, i el primer que comenci amb el vidre ja buit sí.
- **Cada gest surt al registre, amb el lloc i amb quants dits** (0.179.28): una línia `[I][TOUCH]` per
  gest, del tipus `[I][TOUCH] tap 200,400 dx 0 dy 0 spread 0, 1 finger(s), 380 ms`, i el mateix per a
  `drag`, `long`, `two`, `pinch`, `double` i `triple` (`2 finger(s)` quan el gest és de dos). Un gest
  és **un esdeveniment i no un fotograma** —un lliscament es diu una vegada, en aixecar el dit, i un
  toc quan es tanca la finestra del multi-toc—, o sigui que el registre no s'omple. És la línia que
  diu què n'ha fet el sistema d'una mà quan el que veu la persona no quadra amb el que fa la placa
  (docs/85).
- **Un gest de dos dits es diu pel més gran dels dos que pot fer**: si la distància ha canviat més que
  no s'ha mogut el mig, és `pinch`; si s'ha mogut més el mig, és `drag` amb `fingers = 2`. I **els dos
  números van sempre al missatge** (`spread` i `dx`/`dy`), així que una app que vulgui la història
  sencera no depèn del nom.
- **El pessic de gran a petit és del sistema i vol dir «tanca»** (0.163.0). El gest de tancar no és de
  cada app: **el sistema el pren de la cua abans que l'app el llegeixi** i fa una de tres coses. Si
  l'app té **vistes a sobre de la primera** (`app.view_push`), baixa la de dalt i l'app rep
  `on_back(depth)` perquè torni a pintar la pàgina de sota. Si **no en té cap**, tanca l'app, i la
  pàgina que la va obrir torna a la pantalla igual que amb els tres tocs. I si l'app és **un
  llançador** (`"launcher": true` al manifest), **no es tanca**: una placa sense cap pàgina és una
  placa que s'ha d'anar a buscar amb un cable. El llindar és de **60 píxels** de tornada, que és el pas
  que el projecte del paper donava als seus pessics; **un pessic que obre els dits, o que torna menys
  de seixanta píxels, no és del sistema** i l'app el llegeix amb `touch.gesture()` com sempre.
- **I el pessic es pot cedir a la pàgina** (1.1.28): the rule above is the system's because a gesture every app has to implement is
  a gesture one of them will not, però **una pàgina que en fa una altra cosa** —un mapa, que fa zoom amb els dos dits— el demana amb
  `touch.pinch_close(false)` i el llegeix a `touch.gesture()`. És el mateix tracte que els tres tocs i el mateix retorn: la pàgina
  que s'acaba el torna, i el vidre l'ha de tenir el proper que obri.
- **I les altres maneres de sortir fan el mateix camí** (0.163.1): els **tres tocs de la tecla del mig**
  i els **tres tocs al vidre** també baixen una vista i només tanquen quan no en queda cap —una
  pàgina amb una altra a sobre no és l'app—. És una sola funció del nucli (`shell::go_back_one_view`) i
  tres qui la criden, perquè «tornar enrere» vol dir una cosa i tres llocs que la decideixin són tres
  llocs que es poden contradir. La línia del registre diu quin dels dos ha passat:
  `button: three taps, back one view` o `button: three taps, closing the app`. **El llançador és
  l'excepció del pessic i no de les tecles**: tres tocs de la tecla del mig tanquen un llançador, perquè
  aquest gest és la sortida d'una pàgina que s'ha deixat de sentir (i a la pàgina d'inici no hi arriba:
  una graella de cel·les és enfocable i la tecla del mig hi és Enter).
- **El camí del dit, frame a frame** (1.1.30, l'amo: *«l'usuari no te feedback fins que treu el dit i tot es redibuixa»*): the
  machine said a `drag` **only when the finger left**, with the whole travel in it, o sigui que una pàgina que mou el que hi ha sota
  el dit no rebia res fins que el dit marxava. Ara `touch.gesture()` diu **`move`** a cada frame que el dit camina, amb el tros de
  camí des de l'última lectura, i **`drag`** continua volent dir el contacte sencer i arriba en aixecar-lo, que és el que una pàgina
  que només vol el lliscament ja tenia. **Els `move` s'acumulen en un de sol a la cua**: un dit que es mou setanta vegades per segon
  ompliria els quatre llocs de la cua en seixanta mil·lisegons, i la pàgina llegiria quatre frames de camí i perdria la resta —un
  mapa que es queda enrere i no atrapa mai el dit—. O sigui que la pàgina llegeix sempre tot el camí que encara no ha vist.
  **I el `move` és a la cua de qui el llegeix**: cap pàgina d'aquest sistema el fa servir avui —el mapa, que és el que el va demanar,
  no pot pintar mentre el dit camina perquè el tàctil i el vidre comparteixen bus (docs/40, docs/50)—, o sigui que el gest hi és per
  quan una placa amb dos busos el vulgui.
- **Mentre hi ha dos dits, la màquina d'un dit està aturada**: un `pinch` no és un `drag` del dit que
  la placa llista primer, ni una premuda llarga de dos dits és un `long`. Mesurat a la Paper l'1/11,
  que era exactament el que passava abans d'arreglar-ho (docs/50).
- **`size` no és una pressió**: és l'àrea que el xip mesura sota el dit. Dos dits que premen igual de
  fort donen dues mides, i no s'inventa cap escala (docs/50).
- **`read()` no torna a preguntar al xip**: el vidre dona un frame una vegada i qui el pren el neteja,
  o sigui que el nucli el llegeix al seu torn i la crida dona aquesta còpia.
- **Si el dit cau sobre un control enfocable, el sistema el rep primer**: el control agafa el focus i es
  posa `pressed` en baixar, i el clic arriba en aixecar-lo a dins; l'app continua veient el mateix frame i
  el mateix gest a `touch.read()` i `touch.gesture()`, perquè el control no amaga el dit, només decideix
  què fa el clic (docs/30, docs/90).
- **L'event el rep l'objecte que hi ha sota quan comença l'acció** (0.179.34): un contacte té **un sol amo**,
  decidit al frame que el dit cau i que no es torna a preguntar —la barra del sistema, la banda del teclat o
  la pàgina—, i tots els frames que vénen van a aquell. D'aquí surten les tres coses que es veuen:
  - un **lliscament que comença a la barra** és del sistema, i la pàgina no el sent mai (les files de la barra
    i les primeres de la vista són els mateixos números, i per això la pregunta es fa a la primera passada,
    quan encara se sap d'on ve el dit);
  - un **toc o un lliscament que comença en un botó** és del botó, i un que comença en una caixa multilínia és
    de la caixa (que el fa córrer);
  - i **un lliscament que s'acaba damunt d'un botó no és de ningú**: el dit va començar en un altre lloc, i un
    botó que respon el final d'un gest és un botó que actua per una cosa que no ha sentit. El mateix val per a
    la banda del teclat: **un lliscament que la travessa no escriu res**, perquè la banda només es pregunta una
    vegada, amb la fila on el dit va caure (abans es preguntava a cada frame i escrivia la tecla que passava
    per sobre).
- **I dins la pàgina, vint píxels fan que el control deixi de ser de ningú** (0.179.29): passat el mateix número
  amb què es decideix `tap` o `drag`, el control es desprèn i **no clica en aixecar-se encara que el dit acabi a
  dins del seu requadre**. El toc quiet continua clicant: el que es descarta és el contacte que camina.
- **I el que mana és el viatge del contacte sencer, no el requadre on s'acaba** (0.186.1): l'aixecament mira
  quant ha caminat el dit **des d'on va caure** fins allà on és —el número és el mateix vint de dalt— i, si ha
  caminat, no activa res: ni la fila on s'ha aturat, ni el botó, ni el focus que el dit va posar en caure (torna
  a qui el tenia, i si no el tenia ningú, no el té ningú). **Un gest que no troba pàgina tampoc no tria res**:
  fregar cap enrere a la primera pàgina d'una llista no obre la fila de sota el dit ni la deixa triada
  —l'amo: «*estic fent swipe esquerra/dreta i es seleccionen items de la llista… es impossible passar pàgina, es
  selecciona un element i s'acaba obrint (rep el toc i no hauria, el gest no deixa tocs)*»—. La pàgina es demana
  al viatge, i es pregunta **dues vegades**: a cada frame del camí (un lliscament lent) i a l'aixecar (un
  fregat ràpid que el panell va dir d'un sol salt) (`lib/luabind/src/luabind.cpp`, `ui_turn_the_page_of_a_travel`).
- **I el gest d'una llista o d'una graella és de tot el control** (0.187.0; abans era només la tira del paginador
  des de 0.186.3 i tot el terç de baix des de 0.186.4): **qualsevol lloc de la caixa** —les files, el mig, els punts—
  demana la pàgina, perquè el paginador és **dins** del control i un gest damunt seu és un gest del control com
  qualsevol altre. L'amo: *«pots fer que tot el control clami el swipe? si després es fa a la part del paginador
  continuarà sent dins del control llista o grid, oi?»*. No cal cap zona perquè **un contacte que ha caminat ja és un
  gest i no un toc** (des de 0.186.1, els vint píxels de `kTapSlop`): un lliscament damunt d'una fila no la tria ni
  l'obre, i per tant la llista no té res a protegir. **Un toc quiet continua sent un toc** i obre la fila de sota el
  dit, i un toc damunt dels punts salta a aquella pàgina (docs/30, docs/90).
  **I la part blanca d'una graella també, que és la que faltava** (0.189.155, l'amo: *«el control UI Grid ha de respondre al
  swipe també a la part blanca sense icones»*): una graella amb cel·les de l'app **no és un stop del dial** —ho són les
  cel·les, una per una, i la caixa de la graella no es recorre—, o sigui que un dit que anava a parar entre dues cel·les no
  trobava cap control i la pàgina no girava. El gest pregunta ara **quina graella hi ha sota el punt on el dit va caure**
  (`ui_grid_under`, el mateix recorregut de l'arbre que fa el dial però mirant `__icon_grid`), i el que cau fora de tota caixa
  no és de ningú.
- **I el gest que no canvia res no repinta la llista** (0.186.4, l'amo: *«la llista es redibuixa tot i no haver-se
  embrutat?»*): el focus que el dit havia pres en caure es torna a qui el tenia, però **només es pinta si era un
  altre**; un lliscament que no troba pàgina i que no mou el cercle deixa el vidre com era (docs/30, docs/90).
- **I el costat mana en cas de dubte** (0.188.1, l'amo: *«no detecta bé el swipe esquerra/dreta per les llistes»*): una
  mà que llisca de costat **sempre** arrossega cap avall o amunt, i abans l'eix amb més viatge s'emportava la paret —un
  lliscament a l'esquerra amb una mica d'arrossegament podia sortir com «avall», que és la pàgina **anterior**, i el
  contacte quedava gastat—. Ara **fins a quaranta píxels d'arrossegament es perdonen** (`kPageSwipeSlop`) i, des de la
  **0.188.5, el vertical ja no passa pàgina**: el gest de la pàgina és el costat i prou, perquè amb la pantalla girada era el
  vertical qui s'emportava el gest de debò (l'amo: *«per passar pàgina vull dreta/esquerra no amunt/avall»*). **Un gest que
  no troba pàgina no tria res** i no deixa el contacte gastat (docs/30, docs/90).
- **I el ritme del vidre és el del vidre** (0.188.1): el nucli tanca un contacte quan el xip ha callat **tres
  escombrats**, i el número d'un escombrat surt de la configuració del xip (`0x8056`, vint hertz en aquesta unitat, o
  sigui cinquanta mil·lisegons). Amb una finestra de trenta mil·lisegons suposats, un swipe d'una mà es trencava en
  contactes d'un sol frame i la pàgina només es passava amb un fregat ràpid (docs/50, docs/95).
- **Un toc lent és un toc** (0.179.29): el sostre de quatre-cents mil·lisegons que tenia un `tap` deixava un
  forat —un dit premut sis-cents mil·lisegons i aixecat quiet no era `tap` ni `long`, i una app que llegeix
  `touch.gesture()` no rebia res mentre el control de sota clicava—. `held_ms` diu quant ha durat. Un
  `long` es diu mentre el dit encara hi és i **no compta també com a toc** quan marxa.
- **I un altre gest tanca la finestra dels tocs** (0.179.29): un toc, un lliscament curt i un altre toc
  sortien com un `drag` i un `double`, perquè la finestra dels tres-cents cinquanta mil·lisegons no mirava
  què havia passat entremig. El toc que esperava es diu **abans** del gest que tanca la finestra, que és
  l'ordre en què va passar.
- **Sense vidre**: les tres crides responen `nil, E_UNSUPPORTED` i `sys.caps().touch` diu `false`.
- **El marc és el de la vista de l'app, i no el del xip.** El xip compta en 540 × 960 i la pàgina que
  veu una app també, i a sobre **del dret**: es va mesurar l'1/11 tocant les quatre cantonades (docs/95,
  E-6) i el dit arriba on s'ha posat, amb un sol gir que amb la pàgina de fàbrica (270) val zero. La
  conversió la fa el sistema en un sol lloc (`turn_frame()` de `lib/kernel/src/touch.cpp`) i el `dx`/`dy`
  dels gestos surten ja girats: **una app no ha de girar mai res**. Un dit que cau a la barra no
  desapareix i **no es compta com un dit de la primera fila de la pàgina**: es queda en el marc de la
  barra mentre dura el gest —el seu `y` és el de la pàgina i queda per sobre de la vista— i el que fa
  amb ell és del sistema, que és qui sap si és una estirada del panell o una premuda de l'hora (docs/50,
  «El panell del sistema»).
- El que llegeix el panell en bucle i escriu els dits i els gestos ho té al davant: `ui.touch()` torna la
  posició i `ui.touch_progress()` el gest que s'hi està fent.

### El terminal del cable (0.190.222)

L'amo: *«Vull una migració completa de la shell a aquest terminal serie. Poder moure el cursor, fer efectes, i colors dona molta vidilla :)»*.
El que canvia és **com s'escriu la línia al cable**, i res del que hi ha a sota: la shell continua essent el terminal virtual d'aquest sistema
—les comandes, les respostes, les sessions, els `execute`— i qui edita la línia és el **component `console` de la IDF**.

- **Qui edita**: `linenoise`. Fletxes esquerra/dreta, Inici/Fi, Suprimir, amunt/avall per l'historial (setze comandes), **tabulador** que
  completa amb la taula de comandes del shell (`kCommandNames`, la mateixa que `help`), i les pistes en gris quan n'hi hagi.
- **Les respostes tenen format, i qui no vol color no el rep** (0.190.238, l'amo: *«fes la sortida de les comandes mes agradable amb colors,
  format de text, espais, columnes, negretes, subratllats... help podría ser ben bonic de consultar. O stats. mem necessita que arrodonim els
  valors a bytes,Kilobytes, Megabytes....»*): sis tintes —títol negreta i subratllat en el cian del prompt, cap de taula en negreta, clau de
  fila, què és quiet en el gris del mig del vidre, i el verd i el vermell del registre per a un sí i un no— i tres ajudes (`title`, `row` de
  divuit columnes i `row_inline`). **Tot passa per la porta única d'escriptura**, o sigui que `ansi off` treu els codis i el text queda
  alineat igual. **Els bytes s'arrodoneixen a la unitat que es diu** (`human_bytes`: `984 B`, `1.4 KB`, `11.9 MB`, `3.7 GB`, amb divisió
  entera i sense coma flotant), i `mem`, `mounts`, `sessions` i `caps` passen a taules. `help` porta títol, la sintaxi en negreta i color, els
  consells en gris i un peu que diu com es pregunta per una comanda; **i la sintaxi amb tres tintes** (0.190.240): el nom en el cian, el que
  s'ha d'escriure `<així>` en blanc i negreta i el que es pot afegir `[així]` en gris, amb els claudàtors llegits un a un perquè n'hi ha de
  niuats. `ls` diu el camí a dalt, el tipus i la mida en gris, el nom d'una carpeta en cian i quantes coses hi ha al final, i `stats` pinta les
  crides en gris, el total i la mitjana en blanc, i el més curt en verd i el més llarg en ambre. I `free` i `history`, que sortien al tabulador sense tenir cap mà que les
  contestés, ja no hi surten (docs/50, docs/70, docs/75). **`apps` s'hi va afegir a la 0.190.277** (l'amo: *«a la comanda apps li falten
  colors»*), que era l'única taula de text pla: el nom en el cian del que mana, la versió en gris, el títol en blanc, `[card]` en gris
  perquè és un apart i `[needs …]` en l'ambre d'un avís perquè diu que allò no arrencarà aquí. **I `mem count` des de la 0.200.72** (l'amo: *«busca una forma de poder-ho desactivar fàcilment per si tot va massa lent»*): el
comptador del heap sencer té tres nivells —`off`, `big` (blocs de 1 KiB o més) i `all`— i la comanda sense argument diu en quin és i què
ha comptat, **o que no ha comptat res**, que no és el mateix que zero (docs/75). **I `mem blocks` i `version` a la 0.190.289**
  (l'amo: *«la comanda "mem blocks" no te colors. Busca les comandes que no tinguin colors»*): la llista dels blocs porta el títol, el qui de
  cada fila en el gris d'un subjecte, els comptes en el cian del que mana, les unitats i els punters en el gris del que ningú ha vingut a
  llegir, i **els que no hi caben en ambre**; `version` posa el número en el cian i la placa en el gris. Les files tenen un ajudant propi
  (`field_left` i `field_right`) perquè el farcit d'una columna es compta en lletres i no en codis. **El que encara és de text pla**, perquè
  la resposta és d'un altre mòdul i s'hi ha d'anar mòdul a mòdul: `bt`, `wifi`, `ntp`, `provision`, `serial`, `panel`, `splash`,
  `hexdump`, `ansi` i `verbose` — `log` i `stats` ja tenen color (el nivell de la línia i la paleta del mesurador).
- **I l'historial sobreviu al reinici** (0.190.236, l'amo: *«pero usant el disc prefrit per l'usuari, si hi ha SD instal·lada, es l'SD per
  evitar danyar la flash»*): es desa en **`/<disc>/data/history.txt`** quan la sessió es tanca —no a cada comanda, que seria una escriptura
  de disc per tecla— i es torna a carregar quan el terminal s'encén. El disc és el **preferit** de la persona (`cfg auto|sd|littlefs`, la fila
  *Preferred disk*): amb targeta el fitxer hi viu i el flaix no s'escriu, i sense targeta va al flaix, que és l'únic que hi ha. Les dues
  còpies de l'historial —la del terminal i la del fitxer— són les mateixes: `linenoiseHistorySave`/`Load` i prou (docs/50, docs/70).
- **El prompt el dibuixa qui edita**: el shell li deixa el text i no l'escriu (o n'hi hauria dos, i el del nucli quedaria a sota de la línia).
  Va amb **color** —cian el `lunok> `, groc el `lua> `— perquè el terminal en parla; **el registre continua essent text pla**
  (`CONFIG_LOG_COLORS` segueix apagat) i el que es va treure a la 0.190.92/0.190.187 no torna enlloc més.
- **`clear` neteja de debò** (`ESC [ 2 J` i el cursor a dalt) quan hi ha terminal; sense terminal, quaranta salts de línia com sempre.
- **La sonda es pregunta un cop, abans d'encendre l'editor**: `linenoise` mesura l'amplada i el prompt preguntant-ho al terminal (`␛[6n`) i espera la
  resposta; si l'altre cap no és un terminal, el primer caràcter de cada línia es menjaria la sonda. Per això es pregunta primer amb
  `linenoiseProbe()` (mig segon, sense bloquejar) i, si no contesta ningú, **no hi ha terminal i el shell es queda amb el seu editor**.
  El REPL d'Espressif (`esp_console_new_repl_uart`) no es fa servir: quan la sonda falla es queda amb un `fgets`, que és pitjor que el que
  aquesta casa ja té. **Conseqüència pràctica**, i la diu la documentació de la IDF 5.1 (*Console → Line editing*): un monitor que només
  ensenya els bytes crus del port no pot conviure amb l'editor, i els que se sap que funcionen són **GNU screen, minicom i
  `esp-idf-monitor`** (`idf.py monitor`). Amb `pio device monitor` no n'hi ha i el que queda és l'editor de sempre (docs/50, docs/85).
- **Es pregunta si el terminal parla codis, i es diu** (0.190.223): la sonda no només decideix si s'encén l'editor, sinó que **la seva
  resposta és la dada** `IConsole::speaks_ansi` —que l'altre cap entén el cursor, el color i l'esborrat de pantalla—. El prompt amb el seu
  color i el `clear` pregunten això, i **no** si hi ha editor: són dues coses i una banda pot tenir-ne una sense l'altra. I el registre ho diu
  en els dos sentits —`[I][CONSOLE] the terminal is up and speaks ANSI` o `[W][CONSOLE] the other end of the cable does not answer escape
  codes (no terminal)`—, perquè qui mira el registre amb la placa a la mà ha de saber si el que falla és el cable o el driver. **La
  capacitat `ansi` de la 0.190.187 no torna**: allò era un permís per escriure codis des de fora, i això és una dada per a qui ja escriu els
  que li toquen (docs/50, docs/85).
- **On és**: `IConsole::has_a_line_editor`/`speaks_ansi`/`start_the_terminal`/`set_the_prompt`/`take_a_line` a `pal/pal.h`, el terminal a
  `pal_esp32/src/console_line.cpp`, i al nucli el torn tria entre **línies** (terminal) i **bytes** (`feed`, el de sempre) una vegada per
  torn i mai tots dos (docs/50).
- **I el que es perd**: `Ctrl+C` i `ESC` són de l'editor (abandonen la línia, que és el que fa un terminal); els **tres ESC** que aturaven una
  feina de la ràdio i el «qualsevol tecla» que aturava `log follow` passen a ser una línia (Enter). A l'emulador i a la consola del vidre no
  canvia res: allà no hi ha terminal i el camí de bytes és el de sempre (docs/85).
- **Un deute que es veu més**: el teclat Bluetooth entra les seves tecles per `shell::feed`, o sigui pel camí de bytes, i amb el terminal del
  cable enlaire hi hauria **dos editors damunt la mateixa pantalla**. El teclat de l'aire hauria d'entrar per la mateixa porta que el cable;
  queda dit i pendent (0.190.223).
- **`terminal`, que torna a preguntar** (0.190.230): la sonda es fa una vegada a l'arrencada i la sessió se'n recorda; si el monitor apareix
  després —el cas de gravar i obrir-lo a mà—, `terminal` la torna a fer ara mateix, encén l'editor de línia si contesta i torna a decidir el
  color (`cfg/ansi` i la resposta). Si no contesta, ho diu i tot queda com estava (docs/50, docs/85).
- **La paleta és la de 256 colors** (0.190.229, l'amo: *«vull un terminal monitor ANSI de 256 colors»*): `ESC [ 38 ; 5 ; N m`, amb el **51**
  per al `lunok> `, el **220** per al `lua> ` i, al registre, **196** el `[E]`, **214** el `[W]`, **41** el `[I]` i **244** el `[D]` —només els
  tres caràcters del nivell, no la línia sencera—. **El color és una capa que es posa després del filtre**: el que entra al filtre és el
  que ha escrit el sistema, i el que en surt és el que arriba a la línia (docs/50, docs/85).
- **El color és un commutador i és de cada terminal: `ansi on|off`** (0.190.226, l'amo: *«totes les sortides tenen ansi, però amb aquesta opció
  es filtra abans d'enviar a la línia»*, i 0.192.45: *«el valor d'ansi (si/no) ha de ser per terminal, no global del sistema»*). El codi porta els
  codis sempre i **`shell::filter_ansi`** treu cada seqüència `ESC [ … <lletra>` abans que arribi a la línia quan el commutador diu `off`; s'aplica
  a l'única porta del nucli cap a la consola i també a la línia del registre.
  - **A la consola** el commutador és `g_ansi`, es desa a `cfg/ansi` i neix `on`; **l'arrencada la posa a `off` tota sola si la consola no parla
    codis** (`speaks_ansi`), sense tocar la preferència, i ho diu al registre. `ansi` sol diu l'estat de la sessió i el desat; `ansi on` en un
    monitor que no és terminal avisa que els codis li arribaran escrits.
  - **Dins d'una sessió d'una app, no**: cada sessió té el seu commutador (`Session::ansi`), **neix de text pla** i `ansi on|off` només canvia
    el d'aquella pestanya —ni el de la consola, ni la preferència, ni les altres—. És el que fa que el `shell` de Lua no vegi mai un codi: la
    resposta d'una comanda és el que es llegeix en una pàgina, i un `ESC` allà és una fila de lletres que ningú no ha demanat (docs/30, docs/50).
  - **I `clear`**: amb el color apagat no pot netejar amb codis —el filtre se'ls menjaria— i fa pujar quaranta línies (docs/50, docs/85).
- **`log follow` s'atura amb una línia quan hi ha terminal** (0.190.226): `Control+C` i `Escape` són de l'editor i el registre no s'assabentava
  de res; amb el terminal del cable el que arriba és **Enter**, i ho diu quan comença. Mentre dura, **el prompt marxa** (l'editor ja n'havia
  dibuixat un, i un `lunok> ` al davant del registre és brossa) — sense terminal, la tecla de sempre (docs/50).
- **El comptador de la sessió compta línies i no tecles**: cinc minuts sense res és una sessió que es tanca sola (0.190.184), i amb el
  terminal el que compta és **l'última línia acabada** —les tecles les té l'editor i el nucli no les veu—. Una persona que teclegi més de cinc
  minuts sense prémer Enter es trobaria la sessió tancada i la línia perduda; és el preu de no tenir dos lectors i es diu (docs/30, docs/60).

### El panell del sistema: el gest de la barra (0.179.22)

La barra del sistema és la franja de dalt del vidre, i **el dit que hi cau és del sistema** (docs/50). Des
d'aquesta versió, **arrossegar-lo cap avall obre el panell del sistema**: una targeta blanca de les files que les seves claus
necessiten (un terç de la pàgina fins a la 0.192.24) que hi ha sota la barra, amb la línia que la tanca i l'ansalada a la vora de baix —la forma de la
barra del sistema, que és l'agafador del camí d'anada: els de tornada són un toc fora de la targeta i un
lliscament cap amunt que hi comenci (0.179.42, 0.179.49)— i, a dins, **set claus en dues files** des de la 0.192.24 (i **onze en tres
files** entre la 0.190.219 i la 0.192.23): a dalt les quatre que paren la placa —`Poweroff`, `Sleep`, `Reboot` i `Lock`— i, penjada del
mànec, la fila de les ràdios —`Bluetooth`, `WiFi` i `GPS`—. **Les quatre que naveguen —`Settings`, `Home`, `Close` i `Back`— són a la
targeta de baix des de la 0.192.24** (l'amo: *«Tots els botons de fila de Settings han d'anar abaix: Settings, Home, Close i Back al
panell de sistema inferior»*), en l'ordre de la 0.189.158 i amb el mateix dibuix, i el que saben i el que fan continua essent de
`panel` (`a_page_key_is_there`, `press_a_page_key`) perquè no hi hagi dues idees de la mateixa clau (docs/30, docs/50). Fins a la
0.189.150 la targeta era la creu i la fletxa a les dues cantonades de dalt i una fila de quatre al mig. **Les maneres de tancar-lo són
totes de la persona: un toc fora de la targeta** —a la pàgina de sota o a la barra de la qual penja— **o un lliscament cap amunt que
hi comenci**, i res més (0.179.42, 0.179.49).

- **Què és una estirada i què no**: el dit ha de caure **a la barra** (les 48 files de dalt, que no són de
  cap app) i baixar **60 píxels o més, i més del que s'ha mogut de costat**. Una estirada que comença una
  fila més avall és de la pàgina i no del sistema: mateixa llargada, mateixa direcció i l'app la llegeix
  amb `touch.gesture()` com sempre. **Els 60 píxels es compten sobre el moviment del dit i no sobre el de
  la vista**: un dit que cau a la barra es queda en el marc de la barra mentre dura el gest, o sigui que
  arrossegar cent píxels són cent i no cent menys quaranta-vuit.
- **Mentre la targeta hi és, la pàgina no hi és**: `ui.present` i `ui.present_all` **composen el que l'app
  ha dibuixat i no ho envien al vidre** —el quadre quedaria sota la targeta i s'hauria de tornar a
  esborrar—, els controls de la pàgina **no reben el dit** (senten l'aixecament, no la premuda) i **cap gest
  no arriba a l'app**: el sistema se'ls queda tots. És la mateixa decisió que els tres tocs i el pessic de
  tancar: una cosa que el sistema ensenya i governa no la pot desfer una app que no la veu.
- **I quan la targeta marxa, la pàgina torna sencera**: un sol `gc16` de tota la vista, que esborra la
  tinta de la targeta i ensenya alhora els quadres que l'app havia fet mentrestant. Una app no ha de fer
  res per això —no hi ha cap esdeveniment nou i cap crida nova de Lua—: el sistema li dona la pàgina com
  quan canvia una app.
- **Si la pàgina se'n va, la targeta se'n va amb ella**: canviar d'app, girar el vidre, canviar la mida de
  la vista o passar a pantalla sencera baixa la targeta sense pintar res, perquè el canvi que hi ha darrere
  ja renta el vidre, i ho diu al registre (0.179.42). **En pantalla sencera no hi ha estirada**: la barra no hi és i el gest no existeix.
- **I una app no la pot tancar, i a sobre no hi corre** (0.179.42): la targeta penja de la barra, els dits a sobre
  són del panell i la tinta de la pàgina està retinguda, o sigui que el torn de l'app és un torn sota una pàgina que
  ningú mira. Mentre la targeta hi és el nucli **no fa córrer el corxut de l'app** (`shell::poll_app`), ni el cursor
  que parpelleja, ni el present de la banda del teclat: l'app queda **en pausa** i torna on era quan la targeta marxa.
  L'amo ho va demanar així: *«un cop el desplegable es a la pantalla l'app es queda en pausa … Es deixa com estava i es
  resumeix l'execució de l'app lua»*. És el que fa que **cap app pugui tancar el panell**: no hi ha cap camí pel qual
  una app caigui el que el sistema té a sobre (docs/30).
- **El botó de la cantonada tanca l'app del davant, i ara la tanca de debò** (0.179.23, i 0.185.0). L'amo: *«"Close" ha de
  tancar l'app, no anar enrere, per això ja està "Back"»*. Fins a la 0.184.0 el toc passava pel camí únic de sortir d'una pàgina
  (`shell::leave_one_page`), que **torna una vista** quan n'hi ha una a sobre i deixa l'app oberta; ara passa per
  `shell::close_the_app`, que tanca **l'app sencera** amb les vistes que tingui a sobre i fa tornar la pàgina que la va obrir. Un
  llançador no es tanca mai (el sistema ho pregunta abans de pintar) i, si la porta no s'obre, la targeta es queda on és. La
  targeta se'n va amb l'app que es tanca: si ja hi ha una pàgina que ha de rentar el vidre, aquella és la que esborra la targeta
  i el tancament no paga dues passades; si no, la pàgina de sota torna sencera.
- **I la fletxa torna una vista** (0.179.52). L'amo: *«Afegir botó de "back" al panell lliscant de la
  barra de sistema. Per tirar l'app a la vista anterior. A la part esquerra del panell, a la dreta el "close" com fins
  ara. El back ha de ser una icona, com el close»*. El toc no inventa cap camí: demana `shell::go_back_one_view`, la
  mateixa porta que el pessic de gran a petit, o sigui que l'app rep la vista que va empènyer, sent `on_back(depth)` i
  repinta la de sota. La targeta deixa anar la pàgina **sense pintar** i declara que el sistema deu la pàgina sencera,
  i el `present` que l'app fa dins del seu `on_back` és el que renta el vidre i s'emporta la targeta: una passada i no
  dues.
  **Com es dibuixa avui** (0.185.1 i 0.189.152): the mark is the chevron `U+F104` of the clipart —`data/res/icons/back.png`,
  dibuixat per `tools/iconart.py`— i la paraula és `Back`, a dos passos, sota la marca; és la **tercera de les quatre claus
  de la fila de baix** (96 × 104), al costat de la casa, i no es pinta quan no hi ha cap vista a sota. El que queda de la
  primera versió és la història: era un quadrat de seixanta-quatre a la cantonada esquerra (`kBackLeft` i `kCrossRight`,
  els dos vint-i-quatre) i la seva paraula era una **fletxa `←`** d'un sol byte —`0x81`, el codi que CP1252 deixa buit i que
  la cara contestava amb `U+2190` (0.158.0), perquè aquí un text és **un byte per caràcter** i els tres bytes de UTF-8 d'una
  fletxa eren tres caràcters (`â†↓` al vidre, que és com es va trobar)—, i el xevró del clipart la va substituir quan les
  marques del sistema van passar a ser dibuixos del disc.
- **I amb una sola pàgina la fletxa no hi és**: una app que no ha empès cap vista no té on tornar, i un botó que no pot
  fer res és pitjor que cap botó —la mateixa regla que la creu sobre un llançador (0.179.25) i que la casa quan ja hi ets
  (0.189.153)—. El sistema ho pregunta abans de pintar (`apps::views() > 0`), i el lloc de la clau a la targeta és paper: un
  toc allà és un toc a la targeta.
- **I les claus són el mateix botó, sense vores** (0.185.0, l'amo: *«afegeix al panell lliscat … l'icona de Reinciar,
  d'Apagar i de Settings … aquests botons no tinguin vores, l'icona és tot el que es veu i com qualsevol botó s'enfonsa al pitjar»*).
  **Les vuit claus de la targeta van en dues files des de la 0.189.151** (l'amo: *«A dalt de tot Poweroff, Sleep, Reboot una mica
  mes petits (lleugerament, no tant petits com es ara "Home") a la part de dalt del panell. A baix de tot Home, Close i Settings en
  el tamany que tenen ara PowerOff Sleep i Reboot»*, i després *«Posem-los en ordre: "Home" sempre al centre: Settings, Home,
  Close. Posa el lock amb els de poweroff, sleep i reboot: Power off, Sleep, Reboot, Lock»*, *«Back al costat de home»* i, quan la
  fletxa va quedar a frec de la casa, *«al panell desplegable del sistema "Back" està al costat de "Home"... posem-ho així:
  Settings, Home, Close, Back»* (0.189.158)):
  **a dalt, les quatre que paren la placa** —`poweroff`, **`deepsleep` (la lluna, 0.189.25)**, `reboot` i **`lock` (el candau,
  0.189.151)**, en aquest ordre: la son entre el corrent i el reinici, que és el que va demanar l'amo amb *«l'afegeixes al panell
  desplegable del sistema entre el botó de poweroff i el de reboot»*, i el candau al final—, de **104 × 88** (la marca a sobre i
  la paraula a sota, una mica més petits que els d'abaix);
  **a baix, les quatre del sistema** —`settings` (roda dentada), `home` (**la casa**, 0.189.139), `close` (la creu) i `back` (la
  fletxa), en aquest ordre des de la 0.189.158: les dues que van a un lloc a l'esquerra i les dues que tanquen a la dreta, amb la
  creu abans de la fletxa perquè tancar és el que queda quan tornar no hi és—, de **96 × 104**, la mida que tenien les quatre del
  mig. **Aquestes quatre ja no són en aquesta targeta** (0.192.24): les pinta `panel_low`, a frec de la franja de baix, amb la mateixa
  mida, la mateixa marca i la mateixa paraula, i aquí queden les set de dalt amb la fila de les ràdios penjada del mànec perquè el terç
  de la targeta no quedi amb una banda de paper buit (docs/50).
  Totes amb `framed = false` i `icon` a la mateixa clau del sistema: el paper de la targeta és la seva cara, la marca és tota la
  tinta que hi ha, i **el botó s'enfonsa girant-se** quan el dit hi és a sobre (una passada `du` de la clau i després l'acció).
  Totes es calculen en una sola taula (`key_is_there`, `key_box`, `key_icon`, `run_the_key` —les quatre de baix, a `panel_low`, amb la
  mateixa taula i les accions de `panel`, 0.192.24—) i la que no pot fer res no es pinta ni
  es pot prémer —la casa sense `cfg home`, la roda sense `cfg settings` i **el candau sense `cfg lock`** (0.189.150)—.
  **I la lluna surt quan la placa pot tornar d'un son profund** (`power::can_deep_sleep()`): l'hora d'una alarma o **alguna cosa que
  desperti el xip**. A la T5 E-Paper S3 Pro això últim no ho deia ningú i la clau desapareixia quan la cua d'alarmes era buida —que és
  el cas normal—; des de la 0.190.97 la placa ho declara, i des de la 0.190.102 el que declara és **el dit al vidre i l'alarma** i no la
  tecla: el BOOT d'aquesta placa és un *strapping* i despertar-ne és un reset, o sigui que la tecla que demanava tornar deixava el pin
  baix i la placa arrencava en mode de descàrrega (docs/45, docs/50). El reinici i l'apagat passen pel **mateix camí que la consola** (`shell::reboot` i `shell::power_off`), i
  **`settings` obre l'app dels ajustos, i quina és la diu `cfg`** (0.189.109, l'amo: *«Enllaça el botó de Settings del panell
  desplegable de sistema amb l'app <id: settings> Si no està l'app no passsa res»*): la clau llegeix `cfg settings <id>` —`settings`
  de sèrie, i `none` per a una roda que no fa res— i **la mira abans de demanar-la**, perquè el shell tanca la pàgina del davant
  abans d'arrencar la que li demanen i un nom que no és al disc deixaria la placa al prompt amb la pàgina que la va demanar a la
  memòria de ningú. Una roda que no troba l'app **no fa res** i ho diu al registre (`there is no app 'x' on this board`), i quan
  la troba la demana amb la pàgina del darrere (`back`), perquè tancar els ajustos torni on era (docs/30, docs/40, docs/45).
  **El candau és la mateixa porta** (0.189.151, `open_a_chosen_app`) i va amb les que paren la placa: obre la pàgina que diu
  `cfg lock` —`device_lock` de sèrie, i `none` per a un candau que no tapa res— i no decideix res del bloqueig: els tres moments
  en què el sistema es tapa sol són de `kernel::lock`, i aquesta clau és la persona demanant-ho ara (docs/30, docs/60).
- **I les marques són dibuixos del disc, fets com al PaperOS** (0.185.1, l'amo: *«fes les icones dels botons del panell
  desplegable de sistema de nou, usa el mateix que feies amb el PaperOS»*). `tools/iconart.py` dibuixa cada marca en una caixa de
  448 unitats —una funció per marca, la paleta de setze tons amb nom, la vora de tinta de 15 unitats que la reducció no
  s'empassa— i en desa dues coses: el **mestre** a `tools/icons/system/` i la **icona de 64 × 64** a `data/res/icons/`, que és el
  que el disc porta. El nucli llegeix `/res/icons/<nom>.png` (`ui::picture_of_a_mark`), el descodifica i l'escriu a la cara de la
  clau **mapejant els nivells** —el paper del dibuix és la cara i la tinta és la marca, i girats quan la clau s'enfonsa—, i si el
  fitxer no hi és dibuixa les línies que aquest sistema tenia (`ui::draw_icon`), que és el que veu una placa sense la carpeta.
  **La clau s'enfonsa mentre el dit hi és** (0.185.2): el contacte de l'últim torn és el que la gira, i un dit que s'hi està un
  segon també és un toc, o sigui que el gest `long` fa el mateix que el `tap` (docs/45, docs/92).
- **I les marques són clipart, no un dibuix meu** (0.185.2, l'amo: *«usa un clipart, clarament no estàs dibuixant com ho
  feies l'altre dia a PaperOS»*). El primer intent les dibuixava amb primitives i el que sortia era un joc d'icones de casa; el
  que fa el projecte del paper per a la seva interfície és **treure-les d'una família d'icones** (Font Awesome, amb
  `tools/make_keys.py` ja fent-ho per a les cinc lletres del rellotge). `tools/iconart.py` rasteritza ara els glifs
  **`angle-left` (el xevró de la 0.189.33), `times`, `cog`, `redo`, `power-off`, `moon` i `house`** de **Font Awesome Free**
  (5.15.4, i la setena quan és l'única que hi ha: `U+F015` és la casa a les dues), els ajusta al 80 % de la caixa i els
  desa igual: mestre de 448 a `tools/icons/system/` i icona de 64 a `data/res/icons/`. `--only <nom>` refà una sola marca,
  que és com es va afegir la casa sense tocar les sis que l'amo ja havia mirat. **Llicències**: glifs SIL OFL 1.1, icones
  CC BY 4.0, crèdit al `README`.
- **Les tres claus de la ràdio, i el que diuen** (0.190.219, l'amo: *«Posa 3 icones noves al panell de sistema: Una icona de bluetooth
  per encendre/apagar, un de wifi i un de ble-mesh»*, i la tercera és el **GPS** des de la 1.0.13, quan el mesh va marxar del sistema).
  Són la tercera fila de la targeta, al mig, i són les úniques claus del sistema
  que **tenen un estat**: `Bluetooth`, `WiFi` i `GPS`, cadascuna amb la seva marca i la seva paraula, i **la tinta és l'estat** —negra
  quan la cosa és encesa, grisa quan no ho és—, que és el mateix parell de tons de tota la targeta i no un commutador nou. Cada clau
  encén i apaga **el camí que el prompt ja té**: `cfg::set_bt_on` (el de `cfg bt on|off`), `cfg::set_wifi_on` (el de
  `cfg wifi on|off`, 0.190.221) i `cfg::set_gps_on` (el de `cfg gps on|off` i el del botó de l'app, 1.0.13). En tots tres **el que es
  llegeix després és el resultat i no el desig**: una ràdio que no arrenca desfà la tria i ho diu al registre.
  - **La del wifi és un commutador des de la 0.190.221** (l'amo: *«Es ben senzill... igual que el cfg/bt cfg/wifi on/off. Si actives la
    wifi (passes a "on") està apagada en aquell moment, s'inicialitza»*): la seva tinta diu el que diu `cfg/wifi`, encendre-la **arrenca
    la ràdio** si no ho era (el driver es queda instal·lat i el que s'encén i s'apaga és `esp_wifi_start`/`esp_wifi_stop`) i apagar-la deixa
    anar el que hi hagués. El primer intent connectava amb la xarxa desada, i en una placa sense xarxa desada allò era una reacció que no
    arribava enlloc. **El que continua essent cert** és que aquest sistema usa la xarxa i la deixa anar quan la feina s'acaba: el commutador
    diu «la ràdio pot treballar», no «connectat», i per això no s'apaga tot sol quan una tasca acaba.
  - **I les tres no hi són si la placa no les pot fer**: `bt::available()`, `net::available()` i `gps::available()` són la mateixa
    pregunta honesta que la creu sobre un llançador i la lluna d'una placa que no sap dormir —una clau que diu que pot encendre un
    ràdio en un build que no en porta diu una cosa que no és (0.179.25)—.
  - **I la clau és sempre negra: l'estat el diu un cercle** (0.192.46, l'amo: *«Els botons del panell superior desplegable del
    sistema: Bluetooth, Wifi i l'altre han de ser sempre visibles, color negre i un cercle negre al voltant (sense farcit de negre) i
    en cas d'estar activat icona blanca amb cercle farcit negre. Fes les icones una mica més grans»*). Abans la tinta de la marca i de
    la paraula era l'estat —negra encesa, grisa apagada— i un mot gris sobre paper es llegia com una clau que no es pot prémer, que és
    l'única cosa que aquesta targeta no dibuixa mai. Ara **les tres es veuen sempre en negre** i el que canvia és `kMarkRingOff` (un
    cercle de tres píxels al voltant de la marca, sense farcir, amb la marca de la mateixa tinta) i `kMarkRingOn` (el cercle farcit i
    la marca en el paper). El cercle és una opció de `ui::paint_a_button` —`kMarkPlain`, `kMarkRingOff` i `kMarkRingOn`—, o sigui que
    el dibuix del cercle i el de la clau són un de sol, i un `ui.button` d'una app no el veu (docs/30, docs/92).
  - **I dins del cercle, la marca és la de les línies i no la del fitxer** (0.192.46): `picture_of_a_mark` posa el paper del dibuix a
    tot el **quadre** del PNG —així és com una imatge d'un nivell es posa sobre una cara—, i dins d'un cercle aquells quatre cantons són
    un requadre que sobresurt del disc (trobat a l'emulador amb el Bluetooth i el WiFi: fons quadrat, cercle rodó). Les tres ràdios
    tenen el seu dibuix de línies a `ui::draw_icon`, o sigui que el cercle es queda el dibuix i prou.
  - **On són i com hi caben**: la fila és de tres claus de 156 × 100 amb setze d'aire —cent, i no vuitanta, des de la 0.192.46: el
    cercle s'endú una banda de tres píxels i la icona ha de quedar una mica més gran que abans, no més petita, o sigui que la clau
    creix el que el cercle s'emporta (la marca passa de 58 a 68 píxels de caixa)—. **Des de la 0.192.24 són dues files i no tres**, i
    la fila de les ràdios **penja del mànec**: `switch_row_y()` la posa a `card_height()` menys el bloc del mànec i de la línia, i així no
    queda una banda de paper buit sota d'ella. **I des de la 0.192.25 la targeta és aquestes files i prou** (l'amo: *«Ara els panells son molt
    grans per el contingut que tenen, no?»*): `card_height()` deixa de ser el terç del vidre i passa a ser el que el contingut demana
    —dues-centes quaranta files en un vidre de nou-centes seixanta, contra les tres-centes quatre d'abans—, amb el terç només com a sostre
    d'un vidre més baix que les claus (docs/30, docs/92).
  - **I les seves marques són del mateix clipart que les altres vuit** (l'amo: *«Els botons aquests nous no se d'on els has tret pero no
    tenen res en comú. Busca al fontawsome»*): la runa del Bluetooth és **`bluetooth-b`** (`U+F294`, la runa sola i no la insígnia
    quadrada de `U+F293`), el ventall és **`wifi`** (`U+F1EB`) i la mira del receptor és **`crosshairs`** (`U+F05B`, l'anella amb les
    quatre marques i el punt del mig, que és el dibuix de `bar_icons::kGps` i el de la icona de l'app; `location-crosshairs`, `U+F601`,
    seria la germana bona i és de pagament, i el clipart d'aquest projecte és el Free —1.0.13—). `tools/iconart.py` les rasteritza com les altres —el mestre de 448 a `tools/icons/system/` i la icona de 64 a
    `data/res/icons/`, que és el que el disc porta—, i **el Bluetooth és a la família `brands` del clipart** i no a `solid`, o sigui que
    una entrada de la taula de `MARKS` pot dir la seva família (docs/45, docs/92). `ui::draw_icon` en dibuixa les tres amb les
    primitives d'aquest arbre quan la placa no té `/res`, que és el que ja fa amb les vuit altres (docs/50).
- **I les vuit claus porten la seva paraula** (0.185.3, l'amo: *«afegeix text per als botons; "Back" i "Close" al costat de la
  icona … als botons de Settings, Reboot i Powerdown posa text sota cada icona»*). **La paraula és dins del botó** i no a
  fora, o sigui que prémer el nom és prémer la clau, i des de la 0.189.151 **les vuit són del mateix dibuix** —la marca a sobre i
  la paraula a sota, dins del mateix rectangle— perquè la targeta és de dues files d'una sola mena: 104 × 88 les de dalt i
  96 × 104 les de baix. Les cantonades amples de la 0.185.3 —`← Back` i `Close ✕` de 190 × 64, amb la marca a la vora de fora— i
  la separació de quaranta-vuit píxels que el dibuix de l'amo marcava amb `|||` se'n van anar amb la fila de quatre del mig.
  La paraula va a **dos passos** de la cara del sistema: a un pas fa onze píxels i no es llegeix (mesurat a l'emulador), i a dos
  la més ampla, `Poweroff` —noranta-un píxels—, cap en una clau de noranta-sis (docs/30, docs/92).
- **I la casa, la segona de la fila de baix** (0.189.139, l'amo: *«Afegirem un nou botó al panell de sistema, un icona d'una
  casa per arrencar HOME APP»*): `Home` obre **la pàgina de casa**, `cfg home <id>`. Amb una pàgina a sota la demana com la roda
  (`ask_run` amb `back`); **sense cap pàgina la arrenca**, que és el cas que la fa necessària: una placa que torna d'un son sense
  res al davant.
  **I la clau no es pinta quan ja ets a casa** (0.189.153, l'amo: *«No, el home si estem a home no ha de sortir, igual que el
  back no surt si no hi ha back o Close tampoc si estem al home»*): the house of the card is a way **to** the page of the start,
  and a page that is already in front has nothing to be asked of it —la mateixa regra que la fletxa amb zero vistes i que la creu
  sobre un llançador—. Entre la 0.189.140 i la 0.189.152 la clau s'hi pintava i la tornava a arrencar, que és com es va respondre
  a un *«no veig el botó home al panell»* d'una emulador que arrenca **sobre el llançador**: el que es va guanyar amb allò —una
  sortida per a una pàgina de casa encallada— es perd, i el que es guanya és una targeta que no ensenya claus que no et porten
  enlloc. Si `cfg home` no nomena cap app la clau tampoc no hi és, perquè no hi ha res a obrir (docs/30, docs/40, docs/45).
- **I una placa amb pàgina de casa no es queda mai sense pàgina** (0.189.139): tancar l'app —la creu de la targeta, un pessic,
  els tres tocs— quan no hi ha cap app que la demanés deixava **el prompt** al davant, que en una placa sense cable és un
  vidre amb una pàgina que ningú ha pintat: la barra responia, la targeta s'obria i totes les claus deien que no hi havia cap
  app a qui demanar. El camí de sortir acaba ara a `cfg home <id>`, com l'arrencada (docs/30, docs/40, docs/90).
- **I sobre un llançador la creu no hi és** (0.179.25): el llançador és l'única pàgina que no es
  deixa, i un botó que no pot fer res és pitjor que cap botó. El lloc de la clau a la targeta és paper, i un
  toc allà és un toc a la targeta, que no fa res (0.179.42). El sistema ho pregunta abans de
  pintar (`shell::the_page_in_front_can_be_left`, la mateixa pregunta que fa el camí de sortir) i no ho
  endevina pel nom de l'app: ho diu el `"launcher": true` del manifest (docs/40).
- **Les files de la targeta són seves** (0.179.42): un toc **a sobre** de la targeta no la tanca —les files de
  commutadors que vindran prendran els seus propis tocs, i un toc que descarta la targeta seria un commutador que no
  es pot prémer mai—. El que la tanca és un toc **fora** d'ella. Si la targeta es tanca per una cosa que no és un dit,
  ho diu al registre (`the card went with the page it was over`), perquè era un tancament que no es podia explicar amb
  el que hi havia al log.
- **I un lliscament cap amunt que comenci fora d'ella** (0.179.49): el mateix gest que la pàgina de sota faria servir
  per desplaçar-se, i per això 0.179.42 el va treure —però des de 0.179.42 la pàgina **no corre** mentre la targeta hi
  és, o sigui que allà no hi ha res a desplaçar i el dit només pot estar dient que la targeta marxi—. Són quaranta
  píxels cap amunt i més amunt que de costat. **Un lliscament que comença a sobre la targeta no la tanca**: aquelles
  files són de la targeta, i és la mateixa regla de sempre (l'amo del contacte es decideix on cau el dit). L'amo ho va
  demanar amb la placa a la mà: *«afegeix també el swipe up desde fora del panell, que fa que el tancament sigui molt
  més natural»*.

## `imu`

El sensor inercial: **el Matrix en porta un** (MPU6886, a la I2C interna, docs/50) i l'ATOM Lite no.
Una sola crida, perquè les tres coses que contesta el xip arriben en la mateixa lectura i una app que
es vol orientar les vol totes alhora.

| Crida | Torna | Notes |
|---|---|---|
| `imu.read()` | `{ax, ay, az, gx, gy, gz, celsius}` o `nil, error` | Acceleració en **g**, gir en **graus per segon** i la temperatura del xip en **°C** |

- **En una placa que no en té, `E_UNSUPPORTED`.** La crida hi és igual i el que no fa mai és tornar
  zeros: un zero vol dir «pla i quiet», i una app no podria distingir-lo de «aquí no hi ha res».
- **`E_IO` si el xip no contesta.** És un xip en un bus compartit i pot no respondre; llavors la crida
  torna l'error en comptes de quedar-se esperant.
- **Torna de seguida i no és una promesa**: la lectura és al mateix xip i no hi ha res a esperar. Una
  app que la vol cada 100 ms ho diu ella amb `sys.delay(100):await()`.
- **Les tres coses de la mateixa lectura** són a posta: agafar acceleració i gir en dues crides és
  dues mostres de dos instants diferents, i una app que calcula una orientació no ho vol.
- **Els eixos són els del xip, i el sentit de cada un en aquesta placa encara no s'ha mesurat** al
  maquinari (pendent). Una app que en depèn ho ha de poder comprovar en un segon, i per això la que
  hi ha, `tilt`, **ensenya els números a la consola** a més de pintar el llum.
- **No és de nou eixos**: no hi ha brúixola ni magnetòmetre, o sigui que l'orientació que se'n pot
  treure és la de la gravetat i la del gir, no la del nord.
- **El sensor no és del sistema i no té política pròpia**: només es llegeix quan una app ho demana. No
  hi ha res engegat en segon pla ni cap mostreig periòdic.
- Amb `sys.caps().imu` una app sap si tot això existeix abans de demanar-ho.

## `button`

El botó: **l'única cosa que una persona pot prémer** en aquesta placa (docs/50).

| Crida | Torna | Notes |
|---|---|---|
| `button.count()` | enter | Quantes tecles té la placa: **1** a l'ATOM i **3** a la Paper |
| `button.list()` | taula | **Totes** les tecles descrites: `{key, face, spot, kind, group}` de cadascuna. És el que una app llegeix un cop a l'inici |
| `button.info(key)` | taula o `nil, error` | La mateixa descripció d'una tecla; una que no hi és dona `E_INVAL` |
| `button.wait([ms])` | **promesa** | Es resol amb `{key, kind = "press"\|"long", held_ms}` de la primera tecla que es premi; **20 000 ms** per defecte |
| `button.press(key)` | `true` o `nil, error` | **Una tecla que no ha premut ningú** (0.200.5): la tecla passa pel mateix camí que la vora de la placa —el dial, la promesa i `on_button`—, o sigui que una pàgina que només escolta tecles es pot moure del cable. El número surt de `button.list()`; `ui.key` hi posa el nom (`centre`, `up`, `down`) (docs/30) |
| `button.down(key)` | booleà | Aquesta tecla és premuda **ara** (es llegeix en el moment de preguntar-ho) |
| `button.held(key)` | enter | Quants ms fa que és premuda, o `0` si no ho està |
| `button.subscribe(fn, [mode])` | enter o `nil, error` | **L'app entra a la cua de les tecles** (0.180.0): `fn(e)` rep cada event com `{kind, key, spot, held_ms}`, i `mode` és `"cascade"` (per defecte) o `"exclusive"` |
| `button.unsubscribe([handle])` | booleà o `nil, error` | **Surt de la cua** (0.180.0). Sense argument dona la seva pròpia plaça; amb número només l'accepta si és el seu |
| `button.handle()` | enter o `nil` | El número de la plaça de l'app a la cua, o `nil` si no hi és (0.180.0) |
| `button.software()` | booleà | **Si aquesta caixa té un botó de sota el vidre** (0.190.110): cert vol dir que el sistema en fa una **tecla més** —la darrera de `button.list()`, cara `front` i lloc `centre`— quan *Use software button* és encès a la pestanya Input. És el segon botó d'aquesta placa, que no és cap botó: un cercle dibuixat a la caixa que es prem a través del vidre (docs/50) |

```lua
local press = button.wait(10000):await()
console.print('kind ' .. press.kind .. ', held ' .. press.held_ms .. ' ms')
```

- **La tecla 0 és la principal**: a l'ATOM és l'única que hi ha i a la Paper és la **central**, la
  del mig del dial. Les altres són de l'app, excepte en una pàgina amb controls enfocables: allà el
  sistema les fa servir per passar d'un control a l'altre (vegeu `UIButton`, més amunt).
- **I hi ha una placa on les tecles no són per a la pàgina** (0.190.103, l'amo: *«en aquesta placa només tenim un botó físic real, no
  serveix per el focus. En aquesta placa no hi ha opció a focus per botons»*): a la T5 E-Paper S3 Pro el sistema **no** fa servir les
  tecles per moure el cercle ni per prémer el control que el té, perquè el que hi ha és un botó de debò —el BOOT del xip— i la segona
  tecla és la de l'expansor, i cap de les dues no està feta per això. O sigui que **cada pulsació és de l'app** (`button.wait`, la cua o
  `on_button`) també en una pàgina amb controls, i el cercle es mou amb el dit. La placa ho diu (`keys_are_for_the_page`), i les tres
  pulsacions que tanquen l'app no hi perden res: es compten **abans** de la cua (docs/50).

### La franja de baix (0.190.287)

**El sistema té una segona franja, de vint files, al peu del vidre** (l'amo: *«Afegirem unaltra barra de sistema a baix. Això fará la
vista de les aplicacions una mica mes petita»*). És blanca, amb la línia de dos píxels a sobre —l'aresta que comparteix amb la pàgina—
i de moment no hi ha res dibuixat a dins. El que fa és **reservar la banda**, i té tres conseqüències que una app notarà:

- **la vista és vint files més curta**: `ui.caps()`, `ui.height()` i `ui.canvas().height` donen 892 i no 912 al Paper, i una app que
  es fa a partir de `ui.caps()` ja queda bé (docs/30 § la vista);
- **el dit que hi cau és del sistema**, com el de la barra de dalt: no arriba a cap control de la pàgina, **no escriu cap lletra de
  la banda del teclat** i **no prem el botó fals de sota el vidre** (`cfg swbutton`), que era el que feia males passades en aquella
  banda. El propietari es decideix amb la fila on cau el dit i la franja va **abans** que la banda i que el botó (docs/50);
- **una app que demana el vidre sencer no té cap de les dues franges**: `ui.full_screen(true)` les pren totes dues i el llenç torna a
  ser la pàgina sencera.

El gest del **segon panell lliscant** (un lliscament cap amunt que hi comenci) no hi és encara: el que hi ha avui és la franja i el
propietari del contacte, que és el que farà que el dia que hi sigui el gest es llegeixi aquí i **no arribi a l'app**, com passa amb el
panell de dalt (docs/30 § el panell del sistema).

### On és cada tecla, i com està feta

Una app no ha de saber números de GPIO ni de tecles: el que ha de saber és **on** és la tecla i **què
és**. El sistema ho diu amb les mateixes paraules a totes les plaques:

| Camp | Valors | Què vol dir |
|---|---|---|
| `key` | enter | El número de tecla, el mateix que es passa a `down`/`held` |
| `face` | `"front"`, `"back"`, `"left"`, `"right"`, `"top"`, `"bottom"` | **La cara de la caixa** on és: la placa és una capsa de sis cares |
| `spot` | `"centre"`, `"up"`, `"down"`, `"left"`, `"right"` | **On, dins d'aquella cara**: el mig i els quatre costats |
| `kind` | `"simple"` o `"compound"` | **Com està feta**: una tecla sola, o diverses d'un sol component |
| `group` | enter | Les tecles del **mateix component** comparteixen número de grup |

Per què serveix: una app dona **una funció a una posició**, no a un número. La del mig de la cara és la
mateixa posició en un botó sol que en un dial de tres, i el que fa amunt i avall no ha de canviar
perquè la placa tingui una tecla o tres:

```lua
local keys = button.list()          -- {key, face, spot, kind, group}
for i = 1, #keys do
  local key = keys[i]
  if key.spot == 'up' then ... elseif key.spot == 'down' then ... end
end
```

- **`kind` no és un detall**: el botó de l'ATOM i el dial de la Paper són el mateix contacte i no són
  la mateixa cosa de tocar. `"compound"` diu que aquelles tres tecles són **un sol component**, i
  `group` diu **quin**: una placa amb dos botons separats i un dial tindria dos grups.
- **Les posicions són les de la placa i no les de la pantalla**: la tecla és on és el contacte, i la
  rotació de la vista (`ui.rotation`) no la mou (docs/50).
- **Una placa pot dir `up`/`down` on una altra diu `left`/`right`** (0.181.2): el dial de la Paper té
  les seves tres tecles en vertical i les anomena `up` i `down`, i una app que escrigui `spot == 'left'`
  no sent res en aquesta placa. Es llegeix el `spot` i es tracten les parelles com el que són —amunt i
  esquerra són el mateix «enrere», avall i dreta el mateix «endavant»—, que és el que fa el sistema amb
  el dial.
- `button.list()` torna una taula buida en una placa sense tecles, i `button.info` d'una tecla que no
  hi és dona `E_INVAL`: cap de les dues inventa res.
- **Si la pàgina té controls, el dial és del sistema**: `amunt`/`esquerra` van al control anterior,
  `avall`/`dreta` al següent i `centre` activa el que té el focus, amb la volta completa. Aquestes
  premudes **no arriben** a `on_button`; l'app les rep com a `on_focus` i `on_click` del control. Si cap
  control no és enfocable, el dial torna a ser tot de l'app i res d'això no canvia.
- **Hi ha tres maneres de rebre una premuda i les tria l'app**:
  1. **Esperar-la** amb `button.wait(ms)`, que és una promesa: l'app no es congela, el nucli segueix
     girant i la resta del sistema funciona (docs/30).
  2. **Rebre-la** amb el hook **`on_button(kind, held_ms, key)`**, que es crida entre dos torns amb la
     coroutine suspesa —exactament com `on_alarm`— i per tant **no pot esperar**. La tecla va **al
     final** a posta: una app escrita per a l'ATOM que declari `on_button(kind)` o
     `on_button(kind, held)` segueix funcionant.
  3. **Preguntar-la** amb `button.down(key)` i `button.held(key)` dins del bucle de l'app, que és el
     que cal per repetir mentre una tecla es té premuda.
- **Si hi ha una espera oberta, guanya l'espera**: el hook només es crida quan ningú està esperant, i
  així una app no rep dues vegades la mateixa premuda. **I la promesa es resol al torn següent**, que en una
  placa amb tecles és com a molt deu mil·lisegons (0.179.21, docs/10): abans es podia esperar el termini sencer
  de la promesa, o sigui que un `button.wait()` de vint segons era un botó que no responia fins als vint segons.
- **`kind` és `"press"` o `"long"`**: `"long"` arriba **una vegada**, quan la premuda passa d'**1 s**, i
  no quan el dit s'aixeca.
- **El sistema es queda el gest de tancar, i només de la tecla principal**: **tres tocs dins d'1,5 s
  tanquen l'app del davant**, i es compten **abans** d'avisar l'app, o sigui que cap app no s'ho pot
  empassar. És el mateix gest que tres ESC a la consola, amb la mateixa finestra, perquè una persona no
  n'ha de recordar dos. El tercer toc **no arriba** a l'app: se la tanca. **Tres tocs d'una tecla
  lateral no tanquen res**: són d'un menú, no d'una sortida. **En una pàgina amb controls enfocables el
  centre és Enter** i els tres tocs són tres activacions, no una sortida: la sortida d'emergència és
  `ESC` o un control `Quit` de l'app (docs/90).
- **La repetició no és del sistema, és de l'app.** Què fa una tecla que es té premuda depèn del que fa
  la tecla —un teclat repeteix lletres, una tecla de volum repeteix passos, una de menú no repeteix
  res— i per això el sistema només diu **si** és premuda i **quant fa**; el ritme el posa l'app. L'app
  `keys` en fa l'exemple: el primer repetit als **500 ms** i després cada **125 ms**, que és el ritme
  d'un teclat. I pregunta `button.count()` abans de dibuixar res, o sigui que la mateixa app funciona
  amb l'única tecla de l'ATOM i amb les tres de la Paper.
- **Sense app al davant no passa res**: les premudes no es compten ni es guarden, i una app que arrenca
  no es troba un gest a mitges (docs/30).

### La cua de les tecles (0.180.0)

**Les tecles emeten events hi hagi algú escoltant o no**: el nucli llegeix la placa a cada torn, i qui els rep es
decideix per **la cua de subscriptors** que hi hagi en aquell moment. El sistema hi és sempre, com a primer
subscriptor, i és on viuen el dial, la promesa de `button.wait` i el hook `on_button`.

| Mode | Què vol dir |
|---|---|
| `"cascade"` (per defecte) | Es crida **amb els altres**, en l'ordre en què es van registrar. És el mode d'una app que vol veure les tecles i deixar que el sistema i els controls facin la seva feina |
| `"exclusive"` | **Només ell les rep**: la resta de la cua no veu l'event —el sistema inclòs— fins que el doni. És el mode d'un control que s'ha quedat les tecles mentre dura una edició, i el de l'últim que s'hi registra, o sigui que un control pot quedar-se-les per sobre de la cua de l'app |

```lua
local handle = button.subscribe(function(e)
  console.print(string.format('%s %s (%d ms)', e.spot or e.key, e.kind, e.held_ms))
end, 'cascade')
-- ... i quan ja no calgui
button.unsubscribe(handle)
```

- **Una app té una sola plaça**: una segona crida a `subscribe` canvia la funció i torna el mateix número.
  Qui vol una cua per a dos consumidors en fa un de sol que reparteixi —o escolta el control, que és el que
  ja fa—.
- **Els events es queden a la teva funció i no arriben a `on_button`**: una app que s'ha posat a la cua va
triar la cua, i el hook no es diu a més. La promesa de `button.wait` continua guanyant, perquè una app que
espera una tecla està esperant exactament aquella.
- **Si l'app s'acaba, la plaça es dona sola**: la baixa la fa el sistema quan tanca l'intèrpret —acabi bé,
amb un error, amb tres tocs o perquè una altra app pren la pàgina—, o sigui que una app que mor de pressa no
deixa la cua amb un nom mort a dins.
- **Els controls en treuen profit, i és una sola regla**: el control **entrat** —una caixa d'una línia, una de diverses, un
`slider`, que diuen `editing`— té les tecles mentre dura l'edició, com a subscriptor **exclusiu**, i les dona quan en
surt: el centre entra i surt, el dial que se l'emporta també, i una caixa que no vol tecles (un document de només llegir)
se les queda igual perquè el que mana és el control i no el teclat. Dins la caixa les dues tecles són el cursor —esquerra i
dreta en una línia, amunt i avall en una de diverses, amb la columna que tenien— i dins l'slider són el número; una tecla
que no pot moure res es consumeix igual i no camina el dial (0.181.0).
- **El gest del sistema no entra a la cua**: tres tocs de la tecla principal tanquen l'app es compten abans de
repartir l'event, i cap subscriptor no se'ls pot empassar.
- **El nombre de places és vuit** i una cua plena dona `E_NOMEM`: el sistema en té una, un control n'agafa una
altra, la teva app una, i la resta és marge per a un diàleg sobre una pàgina que ja les havia agafades.


## `power`

| Crida | Torna | Notes |
|---|---|---|
| `power.caps()` | `{sleep_light, sleep_deep, battery, charging, wake}` | Un bit només és cert si la placa ho té de debò; `wake` diu de **què** es pot despertar (`"timer, button"`, `"timer"`, `"timer, clock, button"` al Paper —l'hora del xip i la tecla PWR del dial— o `"none"`) |
| `power.battery()` | `{mv, pct, charging, ma?, mah?, mah_full?, temp_c10?, health?, cycles?, mah_design?}` o `nil` | `nil` és **"aquesta placa no ho sap"**, i no és el mateix que zero volts. `mv` és una mesura i `pct` una **corba** (una cel·la de liti no és una línia recta, `hal/battery.h`); `charging` només és cert si la placa ho pot preguntar, i al Paper i a l'emulador és sempre fals. **`ma`, `mah` i `mah_full` només hi són on la placa té un comptador de coulombs** (0.190.155, l'amo: *«Mira els exemples de batería (es el hardware que tenim?) ... Si ens serveixen, afegeix la informació a l'app battery»*): la T5 E-Paper S3 Pro porta un **BQ27220** a `0x55` que diu el corrent que entra o surt de la cel·la —**negatiu mentre alimenta la placa**— i la càrrega que queda i la que cap, que és el que el seu exemple del fabricant imprimeix amb `getCurrent`, `getRemainingCapacity` i `getFullChargeCapacity`. **El camp que el xip no diu no és a la taula** i no arriba com a zero: zero mil·liamperes és una placa quieta i una absència no és una mesura. `ma` no diu el signe del cable: això és `charging`. **I des de la 0.190.156 la cel·la també diu com és**: `temp_c10` (la temperatura del seu propi sensor, en dècimes de grau, `Temperature()` a `0x06` en dècimes de kelvin), `health` (`StateOfHealth()` a `0x2E`), `cycles` (`CycleCount()` a `0x2A`) i `mah_design` (`DesignCapacity()` a `0x3C`, la que la cel·la era de nova) **De mà**: `lua` amb `power.battery()` ensenya els dos camins |
| `power.charger()` | `{vbus_mv?, ichgr_ma?, vsys_mv?, ntc_pct?, input?, charge?, good}` o `nil` | **L'altre xip de la bateria** (0.190.156, l'amo: *«Tenim el PMU molt abandonat ... Busca quin model tenim al T5S3 Pro i implementa'l»*): the T5 E-Paper S3 Pro carries a **BQ25896** at `0x6B` —the maker's README says so and `lib/XPowersLib/src/PowersBQ25896.tpp` is its driver— i el que afegeix a l'indicador és l'altra meitat del quadre. `input` és `"no input"`, `"USB host"`, `"adapter"` o `"OTG"` (`BUS_STAT`, REG0B); `charge` és `"not charging"`, `"pre-charge"`, `"fast"` o `"done"` (`CHRG_STAT`); `good` és la bona alimentació (`PG_STAT`). `vbus_mv` (REG11, 100 mV des de 2,6 V) és el cable i és **absent quan no n'hi ha**; `ichgr_ma` (REG12, passos de 50 mA) és el que entra a la cel·la i **zero quan no carrega** —el registre es queda amb l'últim valor i el filtre el posa l'estat, com fa el mateix driver del fabricant—; `vsys_mv` (REG0F, 20 mV des de 2,304 V) és el rail del sistema; i `ntc_pct` (REG10) és el termistor **en percentatge de REGN i no una temperatura**, que la de la cel·la la diu el BQ27220. `nil` en una placa que no en té |

| `power.sleep(opts)` | **promesa** | `{mode="light" o "deep", in_ms=<ms> o until=<època en segons>}`; es resol `true` quan la placa torna |
| `power.keep_awake(b)` | booleà | L'app diu que està fent una cosa que no s'ha d'interrompre |
| `power.cpu()` | número | La velocitat del processador, en MHz |
| `power.cpu(mhz)` | número o `nil, error` | La fixa. **Els passos són 80, 160 i 240**: un altre número es refusa amb `E_INVAL` i **no s'arrodoneix**. Des de la 0.190.175 el pas que demana és **el terra i el sostre alhora** (un rang d'un sol valor) i **apaga l'escala automàtica**, o sigui que no s'acota al mask: `power.cpu(160)` deixa la placa a 160 i prou, i el número que torna és el que la placa corre |
| `power.cpu_auto([on])` | booleà | **La política automàtica de la velocitat** (0.189.107): es llegeix sola i s'escriu amb `true`/`false`. `power.cpu(<mhz>)` la para (una persona que fixa un pas ho fa per mesurar) i aquesta és la porta que la torna a encendre |
| `power.load()` | **dècimes de punt** i la paraula | **La càrrega del sistema** (0.192.48, l'amo: *«A l'app d'Stats: afegir una pestanya nova: "Load", i anar monitoritzant la cárrega del sistema (comanda load) fent una gráfica»*): el tros de l'última finestra —un quart de segon, o el temps des de l'última vegada que algú la va preguntar si és més llarg— que el nucli ha passat treballant i no esperant —el mateix número que imprimeix `load` al prompt i el mateix que mou la política de la velocitat—, **en dècimes de punt** (`3.4 %` arriba com a `34`, perquè una gràfica d'un centenar de línies no pot perdre el decimal) i, al darrere, la paraula de la política (`low`, `normal` o `high`). **Dues coses i no una** perquè són dos lectors: una gràfica vol el número i una persona vol la paraula. **La finestra és del nucli i no de l'app**: `power.load()` la fa avançar —dues lectures dels comptadors separades per la finestra—, o sigui que qui ho mostreja cada deu segons veu la mitjana d'aquests deu segons i no la finestra de qui hagi preguntat abans (docs/30, docs/50, docs/60) |
| `power.off()` ⏳ | booleà | Apaga la placa de debò: talla el corrent, no arma res i només el botó la torna a encendre. **Al prompt ja hi és** (`poweroff`, que diu si la placa no en té el control, docs/50); des de Lua encara no —`sys.reboot()` sí que hi és des de la 0.171.0, i aquesta és la que li falta—. **`sys.deepsleep()` no és això** (0.189.25): deixa el corrent posat i el xip dorm amb una tecla per tornar, que és una altra baixada |

- **Un son necessita una hora per tornar.** Sense `in_ms` ni `until` no hi ha res per amollar i es
  refusa amb `E_INVAL`: una placa que dorm sense hora espera un dit al botó (docs/60). També es
  refusa si la placa no sap quina hora és: primer `ntp` o algú que la posi.
- **`in_ms` i no `in`**: `in` és una paraula reservada de Lua i una taula amb `in=1000` ni tan sols
  s'analitza (`unexpected symbol near 'in'`, mesurat el 31/10).
- **El son lleuger torna i la promesa es tanca** amb `true`: la memòria, l'intèrpret i la consola hi
  són, i l'app continua exactament on era — però **pot ser abans del que havia demanat**: un botó el
  talla, i també la propera alarma de la cua, que és del sistema i no ha de fer cua darrere d'una app
  que dorm. L'app que necessiti el descans sencer l'ha de tornar a demanar (docs/60).
- **Abans de dormir, la línia s'ha buidat**: el que s'hagi escrit per la consola surt sencer i no
  tallat a mitges, perquè la UART s'atura amb el xip (docs/50).
- **El son profund no torna.** Abans de parar el xip, el sistema **desa quina app hi ha al davant** i
  la tanca amb els seus comiats (`on_pause`, `on_save`, `on_close`); en arrencar, la torna a obrir
  amb **`app.args.restore = true`** perquè llegeixi el que va desar (docs/70, `fs.data`). Per això el
  que s'ha de recordar ha d'anar a **disc**: la RAM no sobreviu.
- **La promesa del son profund no es tanca mai**, i no és un defecte: l'app ja no hi és quan el xip
  torna. L'app que vol fer feina en despertar-se la fa a l'arrencada, mirant `app.args.restore`.
- **Al Paper, un son profund és una apagada**: la placa deixa de tenir corrent i el rellotge la
  torna a encendre a l'hora demanada (docs/50). Què es pot esperar: el xip **compta al segon** fins a
  4 h 15 min (el seu comptador de compte enrere) i, per a esperes més llargues, al minut (l'alarma de
  rellotge). Més d'un dia s'arma **en tandes**: la placa es desperta abans d'hora, no dona l'app per
  desperta —ni la torna a obrir—, i s'apaga un altre cop fins a l'hora bona. Una placa amb el cable
  posat sí que cau al son del xip, que és l'únic que pot funcionar-hi (docs/60).
- **`power.keep_awake(true)`** atura la política d'oci: el sistema **sí que es dorm sol** quan la
  placa té un xip de rellotge, hi ha una alarma pendent i ningú no la fa servir (docs/60), i això és
  el que l'app pot impedir mentre està fent una cosa que no s'ha d'interrompre.
- **On es desperta cada banda**: l'ATOM pel **temporitzador del RTC** i pel **botó** (`GPIO39`); el
  Paper pel temporitzador del RTC i, quan està apagat, per **l'alarma del rellotge** (`"timer,
  clock"`); el PC no dorm: mou el rellotge (docs/85). L'emulador **no es reinicia** després d'un son
  profund, i per això les proves criden `kernel::power::restore_session()` a mà.
- **Les tres velocitats es poden limitar** (0.189.107): `cfg.freq()` diu quines pot fer servir el governador i
  `power.cpu_auto()` si les tria sol; el que la llista limita també val per a una finestra que demana el pas de dalt per
  pintar (docs/50, docs/60).
- **`power.cpu` va de 80 a 240 i prou.** Per sota de 80 l'APB baixa amb la CPU i **cap perifèric del
  core es torna a configurar** (no hi ha ni un `onApbChangeCallback` registrat a `cores/esp32`): el
  port sèrie sortiria amb el baud malament, i és l'única interfície d'aquesta placa. El valor que
  torna és **el que la placa corre de debò** i no el que se li ha demanat: un xip classificat per a
  160 contesta 160 quan se li demanen 240.
- **I el sistema ja no va sempre a la mateixa marxa** (0.179.38): treballa a **160** i només demana el
  topall en els moments en què la feina és previsible que sigui pesada —**l'arrencada** i **el
  llançament d'una app**, tres segons de finestra— i el deixa solo quan la finestra s'acaba. O sigui que
  una app que vol anar de pressa ho ha de demanar ella amb `power.cpu(240)`, i **la velocitat que demana
  algú és la que el sistema torna a posar** quan una finestra es tanca; `power cpu <mhz>` a la consola fa
  el mateix. **Cada canvi és una línia del registre** (`[I][POWER] cpu 240 MHz from 160 (an app is
  starting)`), i la finestra es tanca amb la línia de tornada (docs/50, docs/60).

```lua
-- Es desa el que calgui abans de baixar, i es llegeix en tornar.
function on_save()
  local file = fs.open(fs.data('estat.txt'), 'w')
  if file then file:write(page) file:close() end
end

if app.args and app.args.restore then
  page = tonumber(fs.read(fs.data('estat.txt'))) or 1
end

power.sleep({ mode = 'deep', in_ms = 300000 }):await()   -- cinc minuts
```

El que dorm cinc minuts, desa quantes vegades ho ha fet i ho torna a llegir quan la placa arrenca és
`env` (docs/46). I el que es mesura amb un son és **quant s'ha desviat el despert** de l'hora demanada:
`rtc.now()` abans d'adormir-se, `rtc.now()` en tornar, i la diferència contra els mil·lisegons que es van
demanar.

## `log` ⏳

**Avui no hi és.** El contracte: un anell de línies que una app pot escriure i tornar a llegir, sense
arribar mai a la flash.

| Crida | Notes |
|---|---|
| `log.debug(fmt, ...)` / `log.info` / `log.warn` / `log.error` | Sintaxi de `string.format` |
| `log.dump([n])` | Torna les últimes `n` línies de l'anella com a cadena |

El log no arriba mai a la flash. Si l'app té el port sèrie, el log **no** surt per pantalla: queda a
l'anella i es pot llegir amb `log` des del prompt o amb `log.dump()`.
