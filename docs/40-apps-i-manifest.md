# 40 · Apps i manifest

## Què és una app

Un directori amb un `manifest.json` i el codi de Lua. Res més. No hi ha paquets, ni compilació, ni
binaris: si el directori és al lloc, l'app existeix.

```
apps/
  clock/
    manifest.json
    clock.lua
```

**Una app és un sol fitxer de Lua.** No hi ha `require` ni mòduls: la llibreria `package` no
s'obre a l'intèrpret (docs/20), o sigui que una app que vulgui codi compartit l'ha de tenir al
mateix fitxer.

L'**identificador** de l'app és el nom del directori, i el sistema el guarda en **32 B**: un nom més
llarg es talla i la resta del sistema ja no hi arriba. La convenció és `[a-z0-9_-]` (el que fan
servir totes les del repositori), i no es valida a l'escaneig: un directori amb un nom estrany és una
app amb un nom estrany.

## On es busquen les apps

Des de la 0.88.20 les apps es busquen **en un sol lloc: la porta `/apps`**, que és els dos discs en
una sola carpeta virtual —`littlefs/apps` de la flash i `sd/apps` de la targeta junts—. No hi ha cap
altre camí: el llistat, el `run` i els fitxers propis d'una app (`/res/`) hi passen tots, i mai pel
directori real d'una unitat. L'ordre és la flash primer i la targeta després.

**Un nom que els dos discs tenen es presenta dues vegades.** `<id>` és la còpia de la flash i
**`*<id>`** la de la targeta —**l'asterisc és la marca d'una app redirigida**—, o sigui que les dues es poden llegir
i córrer per separat: `run editor` corre l'app de la flash i `run *editor` la de la targeta, i
el `res/` de cadascuna surt del seu disc. És el que fa que instal·lar una app que ja ve al firmware
sigui una actualització que es pot comparar amb l'original en lloc d'un reemplaçament cec, i que
treure la targeta esborri el nom amb la marca i deixi el de la flash. Un id que només és en un dels
dos discs es troba igualment, sense marca.

**La marca i la unitat són dues coses i cadascuna viu al seu lloc** (0.164.0): **l'asterisc va davant de
l'id** —`*editor`— i **la paraula de la unitat va al final del nom** —`Editor-SD`, o `Editor-Littlefs`
si la còpia fos la de la flash—. Les dues es fan servir per coses diferents: **l'id és un camí**
—`/apps/*editor/res/icon.png` ha d'existir, o el llançador no pot pintar la imatge d'aquella cel·la— i
el nom és el que **una persona llegeix** a la graella del llançador i a la barra del sistema. Abans
d'això el sufix anava a l'id (`editor-SD`) i el camí de la imatge era el d'una carpeta que cap disc té:
el llançador deia `editor-SD has no picture` i la cel·la sortia amb la lletra del placeholder (trobat al
emulador el 8/11). El sistema resol la marca amb la mateixa pregunta que fa el llistat —quina còpia és la
que **no** és la simple—, o sigui que el nom i el camí no es poden contradir mai.

**La targeta només es camina si hi és** (0.87.1): la pregunta és al muntatge de `/sd` i no a una
carpeta, o sigui que una placa sense targeta —o amb una que el sistema no ha pogut muntar— no paga
cap volta pel buit i el llistat no pot ensenyar un disc que no hi és. **I el llistat diu de quin disc
ve cada app de la targeta** (`[card]` al costat del títol): el mateix id pot ser als dos, i qui prova
una versió ha de poder llegir quina de les dues li ensenya. Una app que no es troba diu **on s'ha
buscat**, que és la porta:

```
lunok> run edit
no such app: edit
  apps are in /apps, and there is no card in the slot
```

**Què presenta la porta ho decideix el sistema.** La carpeta virtual no sap què és una app, i el
kernel li dona un presentador al boot (`vfs::set_apps_presenter`, amb `apps::is_an_app`): el que
refusa **no arriba al llistat**, i com que la porta és l'únic punt d'entrada, tampoc no arriba a un
`run` ni a la cerca d'un obridor. Avui la regla és **«la carpeta porta un `manifest.json`»**: una
carpeta que no en porta no és una app i no es veu enlloc, i una que en porta però diu una altra placa
**sí** que hi surt, amb el `[needs …]` que diu què necessita —amagar-la deixaria una persona amb una
app al disc i cap rastre d'ella—. La política és aquí i no al disc: una app que el sistema no vulgui
ensenyar no s'ha de poder llistar per cap altre camí.

El camí d'una app és el que diu **`apps::root_of()`**, i és **sempre la porta**: `/apps/<id>`, tant
si l'app és de la flash (`/apps/squares`) com si és de la targeta (`/apps/*squares`). El que respon
darrere el resol la VFS, i el disc que ha contestat es diu amb `Entry::on_card` —el `[card]` del
llistat— i no amb un camí, perquè `/littlefs` sencer és el disc del sistema i no és d'una app
(docs/70). Els **discs** sencers, `/littlefs/apps` i `/sd/apps`, només surten al missatge de
`repo install`, que diu on ha deixat els fitxers.

**`repo install <app> [owner/repo]`** baixa el directori sencer de l'app —el manifest, el codi i el
que porti a `res/`, carpetes incloses— al disc que la persona ha triat amb `cfg`: la targeta amb
`auto` quan hi és, la flash quan no. Cada fitxer és una baixada de la cua de la ràdio i el llistat de
l'API de continguts de GitHub és el que diu quins fitxers té cada carpeta i des d'on baixar-los
(docs/30, docs/70, docs/75).

**`apps remove <id>` esborra l'app** (0.89.0, i des de la 0.189.157 se n'emporta també el que l'app va deixar armat), i
el nom és el que surt al llistat: `editor` per a la còpia de la flash i `*editor` per a la de la targeta, o sigui que una
de les dues còpies se'n va i l'altra es queda —i quan de la flash ja no hi és, la de la targeta perd el sufix—. Se'n van
**tres coses**: la carpeta de l'app, **les alarmes que hagi deixat a la cua del sistema** i **la seva memòria cau de
sessions** (els blocs de la memòria i els fitxers de `/session/<id>`). La primera és de l'app; la segona és una alarma que
despertaria la placa per a una pàgina que ja no hi és; i la tercera és una còpia del que l'app ja sabia tornar a fer
(docs/30, docs/60, docs/70). **El que es queda** és el que ha deixat a `/data/<id>` i a `/cfg/<id>`: és el passat d'una
persona i no de l'app, i qui ho vulgui esborrar ha de dir aquell camí. Una carpeta de `/apps` que no porta `manifest.json`
**no és cap app** i no es pot esborrar escrivint-ne el nom, i l'ordre diu el disc i tot el que ha tornat:

```
lunok> apps remove squares
apps: squares removed from /littlefs/apps/squares, 2 files, 1 folder, 4028 bytes, 1 alarm(s), 0 session block(s)
```

**La mateixa esborrada, des d'una pàgina** (0.189.157): `admin.uninstall(id)` és la porta que fa exactament això des de
Lua, i torna els quatre números a l'app que la crida —fitxers, bytes, alarmes i blocs de sessió—, que és el que la pàgina
de les apps ensenya abans i després de preguntar-ho (docs/30). Una app **no es pot esborrar a si mateixa** mentre corre, i
la porta ho refusa.

**I el manifest és el que fa que una instal·lació sigui una app** (0.200.9): `repo install` baixa la carpeta del dipòsit sencera
—menys `res/shots`, que és un retrat i no codi—, la fa a una carpeta de feina, i **només pren el nom de l'app si hi ha
`manifest.json`**, si cap fitxer ha fallat i si el reanomenament passa; si l'última passa cau, la carpeta de abans torna del `.old`.
La botiga no té cap cadena pròpia: `admin.install(id)` és la mateixa (docs/30, docs/41, docs/70).

**`apps info <id>` llegeix el manifest d'una app que ja hi és** (0.120.0), clau per clau, amb la
mateixa fitxa que `repo info` treu per a una del repositori:

```
lunok> apps info editor
app: Editor (/apps/editor)
  title       Editor
  version     0.1.0
  author      @lunokjod
  entry       editor.lua
  opens       txt md lua json csv ini cfg log
  opensArgs   -ro
  boards      esp32
  icon        --
  description A graphical text editor on the glass, with the menu bar of the
              system: File opens, saves, saves as and closes a page, and View
              turns it read-only and turns word wrap on and off, the two of them
              with a tick in the menu. A long file carries a scroll bar on the
              right of the box, and the gesture that moves it is the app's to
              register.
```

El que el manifest no diu surt amb un guió llarg i no s'amaga, i un nom que la porta no té és
`no such app: <id>` i no una fitxa buida.

## El manifest

```json
{
  "title": "Clock",
  "author": "@lunokjod",
  "version": "0.1.11",
  "entry": "clock.lua",
  "boards": ["m5stack-atom", "m5stack-atom-matrix", "m5stack-paper", "lilygo-t5s3-epaper-pro", "ttgo-t-koala", "esp32dev"],
  "permissions": ["alarm", "app", "console", "fs", "hand", "sys", "tick", "time", "touch", "ui"],
  "icon": "res/icon.png",
  "description": "The hour, kept by an alarm."
}
```

El que el codi llegeix avui, amb la mida que hi cap:

| Camp | Tipus | Obligatori | Mida | Què és |
|---|---|---|---|---|
| `title` | cadena | **Sí** | 47 B | Nom que es mostra |
| `entry` | cadena | **Sí** | 47 B | Fitxer Lua d'entrada, relatiu al directori de l'app |
| `boards` | taula de cadenes | **Sí** | 8 noms de 23 B | Les plaques on l'app funciona, **pel seu nom i prou** (`m5stack-paper`, `m5-timer-camera-f`…): la família `esp32` ja no és cap valor (1.0.5) |
| `permissions` | taula de cadenes | **Sí** (1.0.0) | 192 B, noms de 23 B | **El que l'app pot tocar** (`sys`, `ui`, `fs`, `a2dp`…, i `admin`): la màquina de Lua es fa amb aquestes taules i cap més, i una que no hi és no és una taula que refusa una crida, és un `nil`. Una app que no en declara cap no en té cap. El manifest que demana una taula que aquesta banda no pot fer **no és una app d'aquí**: no surt a la llista i `run` diu quina li falta (vegeu la secció de sota) |
| `version` | cadena | No | 15 B | Versió de l'app, en `x.y.z` **i puja cada cop que l'app canvia** (0.186.0): la mateixa regla X/Y/Z del sistema dins de l'app, i el commit que en toca un fitxer en puja el número. `tools/check_version.py` ho refusa si no és així (docs/45, docs/80) |
| `author` | cadena | No | 31 B | Qui l'ha escrita (0.120.0) |
| `description` | cadena | No | 159 B | Què és l'app; dues línies amb `\n` si cal (0.120.0) |
| `opens` | cadena | No | 8 extensions d'11 B | Les extensions que aquesta app sap obrir, separades per espais (0.120.0) |
| `opensArgs` | cadena | No | 31 B | Els commutadors que l'app vol quan li donen un fitxer; comença per `-` (0.120.0) |
| `icon` | cadena | **Sí** (0.170.1) | 47 B | La imatge de l'app per a un llistat, relativa al directori de l'app (0.120.0). **Des de la 0.153.0 es pinta**: el llançador `home_eink` la posa a la seva graella amb `apps.list()` i `canvas:image` (docs/30). **Tota app d'aquest projecte en porta una** —vegeu la norma de sota— |
| `splash` | cadena | No | 47 B | La imatge que el sistema pinta abans d'arrencar l'app, relativa al directori de l'app |
| `admin` | — | — | — | **L'app és d'administrador, i des de la 1.0.0 no és un camp seu**: `admin` és **un nom més de `permissions`**. La clau `"admin": true` de les versions anteriors s'ignora com a desconeguda, i una app que la porti sense el nom a la llista **no té la taula**. La taula és el paquet de crides que canvien el sistema i no la pàgina (docs/30), i el que la demanen avui és `device_lock` (el pany, que amb `admin.LockScreen(true)` treu la barra del sistema), `appinfo`, `files`, `moonlight`, `settings`, `wifi`, `bluetooth`, `gps`, `cameras` i `camera_on_demand` —les que obren un tallafoc o toquen una altra app— (docs/30, docs/40 § els permisos, docs/45) |
| `launcher` | booleà | No | — | **L'app és un llançador** (0.153.0): `true` vol dir que la graella d'un altre llançador no la llista. Continua sent una app —`apps` la mostra, `run` l'arrenca i obre el que sap obrir—, i el sistema no ho endevina pel títol ni per l'id: ho diu l'app. Un valor que no és `true` ni `false` es deixa fora amb una línia del registre i no s'endevina. **Des de la 0.163.0 també és la pàgina que un pessic no tanca**: el gest de tancar és del sistema i ho pregunta aquí, perquè una placa que es quedés sense cap pàgina s'hauria d'anar a buscar amb un cable (docs/30) |

`mem_kb` **segueix sense existir** i s'ignora com qualsevol camp desconegut: el sostre de memòria és el de la placa
(docs/75). **`permissions` sí que existeix des de la 1.0.0** i és la llista amb què es fa la màquina de Lua (vegeu la secció
de sota): el que va començar com un senyal solt —`admin`, a la 0.189.99— és ara **un nom més d'aquella llista**, i la clau
booleana de les versions anteriors es queda com a text que ningú no llegeix. El que **no** és un permís: una manera de
preguntar al sistema si un pot —no hi ha cap crida que digui «soc administrador»—, i no es pot canviar en marxa: les taules
es fan o no es fan abans que l'app corri cap línia (docs/30, docs/45).

**Els cinc camps de la 0.120.0 venen de les apps de PaperOS** (`data/app/*/manifest.json` del projecte
germà, vint-i-quatre apps): totes hi escriuen `author` i `description`, vint-i-tres hi escriuen `icon`,
quatre hi escriuen `opens` amb una **llista** d'extensions i una hi escriu `opensArgs`. Aquest sistema
en llegia un i mig —un `opens` d'un sol nom— i la resta era text al disc que no arribava enlloc. Ara es
llegeixen tots cinc, i els que l'app pot veure els rep a `app.info()` i a `app.args` (docs/30).

Regles de validació, totes amb error clar i el nom del camp:

- Si falta un camp obligatori, o és buit, l'app **no es carrega** i el motiu surt per la consola.
- `entry` ha d'existir i no pot sortir del directori de l'app (ni `..` ni camins absoluts). Es
  comprova a l'escaneig, no a `run`: una app que no es pot obrir **no surt a `apps`**, i el log diu
  `[W][APPS] <id> has no entry file (<camí>)`. Una app llistada que després no arrenca seria una mentida.
- **Cada nom de `boards` és una placa i prou** (1.0.5, l'amo: *«"esp32" es massa generic»*): `m5stack-atom`,
  `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev` i, des de la 1.0.20,
  **`m5-timer-camera-f`** (la TimerCamera-F, la primera placa amb càmera: cap vidre, cap tecla i un sol llum, docs/50). Fins a la 1.0.4 un
  manifest podia dir la família (`esp32`) i volia dir qualsevol placa del xip, i el que això feia era que una app que
  només té sentit en un vidre i una que vol un LED diguessin el mateix. Una app que va a totes les plaques del xip les
  nomena les set, i el detall del que **necessita** el diuen `permissions` i `needs` (vegeu més avall). El **build** no
  accepta la família: `tools/check_permissions.py` refusa el manifest que la nomena i diu quins són els noms que valen
  (1.0.5). El lector del nucli i `make_disk.py`, però, encara la contesten, o sigui que una app **instal·lada de fora** del
  build que digui `esp32` segueix corrent a les plaques del xip en lloc de quedar-se morta. L'app corre si
  la placa actual hi surt pel seu nom. Si no hi surt, **l'app no desapareix**: `apps` la llista amb què
  necessita (`[needs m5stack-atom-matrix]`), `run` la refusa **abans de fer cap VM** i diu les dues
  coses en una línia (`elsewhere runs on m5stack-core2 and this board is m5stack-atom`), i no pot ser
  el gestor de cap extensió (un gestor que no pot arrencar no obre res). Una llista buida, o que
  falta, és una altra cosa: **no és una app** a cap banda.
- **Una llista de més de vuit noms es refusa sencera, i es diu per què** (0.88.11): el sistema en
  guarda vuit (la fila `boards` de la taula), i una llista amb un nom deixat fora diria que l'app
  corre on no corre. El que **no** passa és que la línia digui el que no és: quan el manifest en
  nomena nou, el log diu `apps: <id> names 9 boards and this system carries 8` — i no pas «does not
  say which boards it runs on», que seria una mentida sobre un fitxer que sí que ho diu. La fitxa de
  `repo info` diu el mateix en una línia (`boards      9 in the manifest, more than this system
  carries`) en lloc d'un guió.
- **El maquinari que l'app necessita, i el sabor del firmware, són `needs`** (1.0.5): una llista de capacitats de la
  placa —`display`, `led`, `touch`, `battery`, `imu`, `env`, `net_wifi`, `lora`, `gps`— i de serveis que no són una taula
  —`bluetooth` i **`a2dp`**, que és el sabor—. **I des de la 1.0.19 les tres preguntes del veredicte són a la porta del `run`**
  (l'amo: *«ja que el manifest dona la llista de capacitats, no cal que les apps reguntin si hi ha vidre o no»*): una pàgina que
  demana el vidre en una placa de llums es refusa **abans de fer cap VM** amb la frase de la peça que falta
  (`tetris needs display and this board has not got it`), i el mateix val per una app de l'emulador llançada amb `--run`. El que
  els `needs` garanteixen **no es pregunta dins de l'app**: quaranta pàgines portaven un `if not sys.caps().display then … return`
  que deia el que el manifest ja deia, i s'han tret. El sistema les comprova contra el HAL, i **el que falta es diu amb la
  seva paraula**: una app d'A2DP en una banda sense la font de so no arrenca amb `needs the a2dp table and this build
  has none`, sinó amb `needs the A2DP source, which only the m5-atom-lite-bluedroid-idf band carries` — que és l'única
  cosa que li diu a una persona què ha de gravar a la placa. Un `needs` que no és cap capacitat d'aquest sistema es
  tracta com el que és: `asks for hardware this system does not know`. **La llista no s'hereta de res**: la posa el
  manifest, i només per al que fa l'app inútil —una app que demana la taula `touch` també va amb les tecles, i `settings`
  i `shell` han de córrer a l'ATOM— (docs/30, docs/50).
- **I les tres de la càmera** (1.1.0, docs/47): `camera` és una capacitat de la taula del HAL com el GPS —una placa amb sensor—, i
  `net_web` i `net_mdns` són **el que el build sap fer amb la xarxa** (escoltar i anunciar-se). No són maquinari i no són una
  `kCap*`: el que les contesta és la taula de Lua que hi ha darrere (`web`, `mdns`), o sigui que una app que demana `web` en una
  banda que no el compila no arrenca amb `needs the web server, which this band does not carry (LUNOK_WEB)`. Els permisos
  `camera`, `web` i `mdns` són els d'aquestes tres taules (`TABLE_NEEDS` les lliga: `camera→camera`, `web→net_web`,
  `mdns→net_mdns`). **`sensors` no hi és, i és una correcció** (1.1.35, l'amo: *«que te a veure l'app d'energia amb els sensors
  d'env?»*): la taula és **tots** els punts de mesura de la placa —els volts i els ampers de la cel·la, els del carregador, els de
  l'aire— i preguntar-la és una pregunta i no una promesa, o sigui que una app que en llegeix els elèctrics corre en una placa que
  només té aquests. La capacitat `env` és el termistor i el baròmetre i la demana qui en vol el número (`env.read`, com `meteo`), i
  la regla de l'altre costat —un maquinari demanat ha de tenir la seva taula— és la que ho lliga. Fins a la 1.1.34 aquesta línia
  deia `sensors → env`, i el que va fer va ser que `energy` demanés un sensor que no fa servir i quedés refusada a cinc de les sis
  plaques, el T5S3 inclòs.
- **I el que aprofita si hi és no es diu `needs` sinó `optional`** (1.0.10): una llista de la mateixa mena que **no decideix res**.
  `runs_here` no la mira, `needs_here` no la compta i la fitxa la diu a part del que la pàgina demana, perquè el que una
  persona ha de saber és que l'app va igual sense allò. El primer que la porta és `map`, que fa servir el receptor si la placa
  en té i que, si no, s'obre a la plaça de Catalunya i es deixa moure amb el dit (l'amo: *«L'app pot usar GPS, pero es
  opcional»*). Un nom que no és d'aquest sistema, o un que ja és a `needs`, es refusa: dir dues vegades el mateix de dues
  maneres és una fitxa que no se sap llegir (docs/40, docs/50).
- **`esp32dev` és una placa pelada i no un comodí.** No porta cap botó, o sigui que una app
  que **necessita** tecles les ha de nomenar pel seu nom (`m5stack-atom`, `m5stack-paper`) i no pot
  dir `esp32`: el manifest diu on l'app **funciona**, i la família sencera inclouria una placa sense
  res per prémer. Una app que demani les tecles nomena les cinc plaques que en tenen, una per una
  (`m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala` i `lilygo-t5s3-epaper-pro`;
  la TimerCamera no en té cap que el sistema pugui llegir, docs/50).
- **L'emulador no és cap placa i no es nomena, però diu quina és.** `sys.board` a l'emulador diu el
  **model que se li ha dit que sigui** —`--board m5stack-paper`, que és obligatori—, i
  `sys.emulator` continua cert (docs/85). Com que respon **un** nom i no tres, `boards` es compara al
  PC exactament com a la placa: una app del model corre i una d'un altre model es refusa, dient les
  plaques que vol i quina és aquesta. Cap manifest ha de dir `emulator`, que no és cap placa; si algú
  l'hi posa, no el troba enlloc i la prova que repassa el repositori ho vigila.
- **El dipòsit publica `apps/index.txt`, i el genera un tool** (1.0.6): one line per app —`id`, title, version, `boards`, `needs`,
  `permissions`, with a tab between them— so that a shop can say which of forty apps run on a board with **one** download and without
  forty manifests. It is `tools/gen_index.py`, it is written from the manifests themselves, i el build el comprova com els permisos:
  un índex que no sigui el que els manifests fan és una botiga que menteix de cada app que llista (docs/41, docs/80).
- **`apps` llista totes les apps, i les que no hi corren ho diuen** (1.0.5, l'amo: *«La comanda apps ha de mostrar totes les
  apps, però senyalant les no compatibles i el conteig de número d'execucions com ara»*): fins a la 1.0.4 una app que demanava
  una taula o un maquinari que aquest build no fa **no sortia** —i deixava una app al disc d'una persona sense cap rastre—;
  ara hi és, amb el seu `[needs ...]` en ambre i el comptatge d'usos quan `cfg sort` ho demana. El motiu llarg, en una frase, el
  diuen `apps info` i la fitxa de la botiga, i surt de la mateixa funció (`apps::why_not`) perquè les tres portes no puguin
  donar tres respostes (docs/30, docs/41).
- `opens` **és una llista d'extensions en una cadena** (0.120.0): `"txt"` i `"txt md lua json"` són el
  mateix camp amb un nom o amb vuit, separats per espais. Cada nom s'accepta amb punt o sense (`"epub"` i
  `".epub"` són el mateix) i es compara **sense distingir majúscules**. Una paraula que no és cap extensió
  es descarta amb una línia que la nomena (`apps: <id> declares an opens that is not an extension (nope/xx)`),
  i una llista de més de **vuit** noms conserva els vuit primers i diu els dos números
  (`apps: <id> names 9 extensions and this system carries 8`): a diferència de `boards`, una llista
  d'extensions que no hi cap **no es refusa sencera**, perquè una app que obre vuit extensions de quinze
  és més útil que una app que no n'obre cap, i el que no passa és que el registre calli. **Un nom de més
  d'onze bytes no es talla**: es descarta amb els dos números
  (`apps: <id> names an extension of 14 bytes and this system carries 11`), perquè una extensió amb
  l'última lletra perduda seria un gestor per a un fitxer que ningú no té.
- **`opensArgs` són els commutadors de l'app, i el sistema no els llegeix** (0.120.0): el valor ha de
  començar per `-` (`"-ro"`), i arriba a l'app tal com està escrit a `app.args.flags`, on només l'app sap
  què vol dir. Un valor que no comença per `-` es descarta amb una línia
  (`apps: <id> has an opensArgs that is not a switch (ro)`), perquè donar a una app una paraula qualsevol
  com si fos un commutador seu és pitjor que no donar-n'hi cap. Al repositori només el fa servir
  `editor`, que obre la pàgina en només lectura quan el sistema li passa un fitxer. **I només quan el
  fitxer el dona una porta** (0.200.45): una pàgina que **torna** —d'una apartada per una finestra
  d'alarma o d'un son— porta el camí que tenia però no és el sistema obrint un fitxer per algú, o sigui que
  no rep els commutadors del manifest; si els rebés, l'`editor` tornaria de només lectura i la persona
  trobaria tancat a la ploma el document que estava escrivint (docs/30, docs/60).
- **`icon` és la imatge de l'app per a un llistat, i es comprova com el `splash`** (0.120.0): el nom s'ha
  de quedar dins del directori de l'app —un camí absolut o amb `..` es descarta amb una línia— i res no el
  pinta encara, perquè la pàgina que llistaria les apps a la pantalla no existeix; `apps info <id>` és on
  es veu. Quan arribi aquesta pàgina, la imatge és allà i el manifest no s'ha de tocar (docs/90).
- `author` i `description` són decoració (0.120.0): no es refusa res si falten, i un text més llarg que
  la seva mida es talla —31 B i 159 B—, que és el que la taula promet. `description` conserva els `\n`,
  perquè les descripcions de les apps de PaperOS són de dues línies i `apps info` les treu tal com són.
- **`apps info <id>`** (0.120.0) és la fitxa d'una app que ja és al disc: la mateixa que `repo info`
  ensenya per a una del repositori, amb una línia per clau i un guió llarg al que el manifest no diu.
- **`splash` és una imatge de dins l'app i res més** (0.114.0): el nom s'ha de quedar dins del
  directori de l'app —un camí absolut o amb `..` es descarta amb una línia al registre— perquè un
  manifest que apunta fora del que porta és un manifest que menteix. Un nom que hi és però no és
  cap imatge **no es refuseix aquí**: l'app arrenca igualment i el registre diu per què no s'ha
  pintat, perquè el dibuix és decoració i una app que no arrenca per una imatge és pitjor que una
  app sense imatge. La imatge es pinta amb `splash` —la mateixa crida dels moments del sistema,
  neteja de tot el panell i al mig— **just abans que arrenqui l'intèrpret i després que la pàgina
  de l'app estigui preparada** (0.118.1: l'`attach` de la vista neteja el vidre quan la pàgina
  anterior hi havia pintat, i pintar abans volia dir una imatge que ningú no arribava a veure), i
  la primera pàgina que l'app presenta se l'emporta (docs/30, docs/50, docs/92 §33).
- **I des de 0.151.17 la imatge surt abans de carregar l'app i abans de la màquina de Lua**, i no
  només abans de l'intèrpret: l'arrencada es fa en dos trossos. El primer és `find_app`, que només
  mira el llistat i llegeix el manifest —dues copies de cadenes i prou—, i és el que diu com es diu
  la imatge; el segon és `read_source`, que és el que costa (un bloc de 98 304 B del munt i la
  lectura del fitxer) i va **després** d'`ui::attach()`, del `splash::show` i del títol de la barra.
  Així el vidre ensenya el dibuix mentre es llegeix l'app i mentre es construeix la màquina, que és
  el que es veu quan una app triga. L'ordre dins del primer tros és el de sempre —`attach`, imatge,
  títol— perquè l'`attach` neteja el vidre (0.118.1); el que ha canviat és que el títol de la barra
  ja no espera l'intèrpret. Si la lectura de l'app falla, la vista i la barra es tornen a donar
  (`ui::give_back_the_glass()` i `bar::title("")`), perquè ja eren de l'app que no arriba. Una
  finestra d'alarma (`run_window`) **no** pinta cap imatge: no és una arrencada ni té pàgina pròpia,
  i fa servir `load_source`, que és els dos trossos junts.
- **I qui arrenca diu si la vol** (0.179.33): `shell::start_app(id, splash)` té dues maneres i la targeta
  **no s'endevina pel manifest**. El **boot de l'app de casa no la pinta** —el vidre ja té la imatge de
  l'arrencada del sistema, i una segona és una rentada i una targeta per a una cosa que la persona acaba de
  veure— i **la tornada a un llançador sí**: quan una app de Lua s'acaba, la pàgina d'on venia arriba amb la
  seva targeta, que és el moment per al qual es va dibuixar (l'amo: *«en launcher no ha de mostrar l'splash
  rera el boot, tenim l'splash del sistema. L'splash del home s'ha de mostrar al tancar una app lua i tornar
  al home»*). Les altres arrencades —`run <id>`, una app que en demana una altra, una alarma que la puja—
  la pinten com sempre.
- **La targeta del llançador és la recepta del projecte** (0.179.30, retallada a 0.179.39): `home_eink` porta
  `res/splash.png`, **189 × 425 i 5 115 B**, composta amb `tools/app_splash.py` a partir del **mestre** de
  la icona —`--icon apps/home_eink/res/icon-source.png --title Home --foot lunokOS`—, que és 448 × 448 i
  baixa a 232 en comptes d'ampliar la de 94: la targeta surt més fina **i pesa menys** que composta de la
  petita (11 824 B). És **una targeta i no una pàgina**: el sistema la centra sobre el paper, o sigui que
  **93 005 píxels** per decodificar i no els 518 400 d'una imatge de tot el vidre, i **5,5 KB** de disc i no
  els **246 240 B** d'un pla del vidre (`res/splash.e4`), que seria l'única cosa més ràpida de pintar i la
  més lenta de llegir. Un llançador que és el disc sencer no pot pagar el pla: la targeta és la que es
  llegeix de seguida, i és també l'única de les dues que sobreviu a un gir de la pàgina.
  **I des de la 0.179.39 l'eina escriu el dibuix i prou**: la composició es retalla al que hi ha dibuixat —**2
  píxels** de marge des de la 1.0.14, que abans eren dotze—, o sigui que la targeta va passar de 420 × 520 i 6 906 B a
  209 × 445 i 5 585 B (**−57 % de píxels**), la del lector de 420 × 520 i 6 876 B a **203 × 431 i 6 132 B**, i amb el
  marge de dos la del llançador torna a baixar a **189 × 425 i 5 115 B**.
- **I la de les cares existeix des de la 0.179.51**: `fonts` llegeix el directori sencer de `/fonts` i obre una cara de
  cada format, o sigui que **una arrencada seva són fitxers de disc** i la targeta és el que hi ha al vidre mentre
  passen —`--icon apps/fonts/res/icon-source.png --title Fonts --foot lunokOS`, **189 × 427 i 5 184 B**, la mateixa
  recepta del mestre de 448 i no de la icona de 94— (docs/50).
- **La imatge d'un splash és el dibuix i prou** (0.179.39): el sistema en treu **el fons de la pàgina del seu marge**
  (si més de la meitat de l'anella exterior és fosca, la pàgina és tinta; si no, paper) i **descarta l'aire uniforme** que
  envolta el dibuix, que és el que es queda al mig del vidre. O sigui que una imatge no ha de tenir vores blanques ni ser
  la mida de la pantalla: com més petita és, menys bytes es pugen, menys píxels es descodifiquen i menys superfície mou
  el panell. `tools/app_splash.py` retalla la targeta al que hi ha dibuixat amb **2 píxels** de marge (docs/50).
  **I el marge era dotze fins a la 1.0.14** (l'amo: *«l'imatge ha de ser el mes petita possible i sense vores. splash ja
  centra la imatge i escull el color de fons automàticament. No malgastis espai en blanc de fons»*): amb el sistema
  retallant l'aire uniforme i pintant la pàgina del color de la vora, els deu píxels de més de cada costat només eren
  bytes de pujar i de descodificar, o sigui que **les onze targetes** es van refer amb dos —de 209 × 445 a 189 × 425 la
  del llançador, de 256 × 471 a 234 × 450 les de picross i sudoku, i 18 107 B a 7 562 B la del sudoku—. El marge no és
  zero perquè l'anella de la vora és el que `background_of` llegeix per triar el color de la pàgina.
## Els permisos: el que una app pot tocar (1.0.0)

Fins a la 0.200.80 la màquina de Lua es feia sencera per a tothom: **trenta-tres taules** —`sys`, `ui`, `fs`,
`bt`, `json`, `http`…— construïdes abans de la primera línia de l'app, tant si la pàgina en feia servir una com
si no. Mesurat a l'emulador: **27 206 B** de taules del sistema damunt dels **14 461 B** de la biblioteca de Lua.
En una placa de 181 KB d'heap on una app i la font d'A2DP no hi caben juntes, això és la diferència entre una
pàgina i un `not enough memory` (docs/75).

Des d'aquesta versió **l'app diu a què arriba**:

```json
"permissions": ["console", "fs", "sys", "ui"]
```

I la màquina es fa amb aquestes i prou. Tres coses que això vol dir, i que no són la mateixa:

- **Un permís que no es declara no existeix.** No és una taula que contesta `E_UNSUPPORTED`: és `nil`, i una
  pàgina pot preguntar `if a2dp ~= nil then`.
- **Una app que no declara res no té cap taula.** No és un descuit que el sistema tapi: és una app que només
  escriu Lua, i n'hi ha —una calculadora que només fa crides de la biblioteca no necessita res més—. El
  `tools/check_permissions.py` és qui diu si el manifest s'ha descuidat un permís que el codi fa servir.
- **Un permís que aquesta banda no pot fer és una app que aquí no corre.** `a2dp` només hi és on el xip té una
  font de so, `lora` on hi ha ràdio, `hand` i `gps` on hi ha el servei; i un nom que aquest sistema no coneix
  tampoc no s'inventa. Aquesta app **no surt a la llista** —ni a `apps`, ni a la graella del llançador— i `run`
  la refusa amb el motiu (`elise needs the a2dp table and this build has none`). No és el mateix cas que una app
  d'una altra placa, que sí que es llista amb el seu avís: allà hi ha una cosa que una persona pot fer el dia que
  gravi aquella banda, i aquí no hi ha res a fer.

**`admin` no és una clau de si o no i no té camí propi**: és un permís més de la llista. El que fa és el que fa
qualsevol altre —la taula `admin` hi és o no hi és, abans que l'app corrí una línia, i no s'hi pot preguntar en
marxa—, i el que dona són les crides que canvien **el sistema** i no la pàgina: el pany i la targeta del sistema,
esborrar la memòria cau d'una app o una app sencera, i instal·lar-ne una (docs/30, docs/45). Fins a la 0.200.80
es demanava amb `"admin": true`; els manifests d'aquest repositori ja no la porten i el camp desconegut s'ignora.

**I des de la 1.0.18 és també el que gira els killswitchs** (l'amo: *«els botons del panell desplegable Wifi,
Bluetooth i GPS son killswitch. Les apps admin poden també activar i desactivar el killswitch. Les apps sense admin
només poden consultar si tenen permis i si fan cap petició el sistema els deixa o no segons l'estat del killswitch»*):
`cfg.bt(on)`, `cfg.wifi(on)`, `cfg.gps(on)`, `gps.on()` i `gps.off()` contesten `E_PERM` a una pàgina que no porta
`admin`, i llegir-ne l'estat és el permís de sempre (`cfg`, `gps`). Les que el porten per aquest motiu són
`bluetooth`, `wifi`, `gps` i `settings` —les tres pàgines del servei i el panell del sistema—, i `btkbd` i `bthid`,
que abans encenien el Bluetooth tot sols per poder escriure, avui només demanen el servei i diuen quina clau falta
(docs/30, docs/50).

Els noms que es poden demanar són els de les taules que el pròleg construeix:

`Promise`, `admin`, `alarm`, `app`, `apps`, `a2dp`, `bt`, `button`, `cfg`, `console`, `crypto`, `env`, `epub`,
`fs`, `gps`, `hand`, `http`, `imu`, `json`, `led`, `lora`, `net`, `power`, `qr`, `rle`, `sensors`, `serial`,
`sys`, `term`, `tick`, `time`, `touch`, `ui`.

Una nota que estalvia una estona de diagnòstic:

- **`sys` porta la memòria de sessió** (`sys.session`): el bloc que torna és un *userdata* i la seva metataula es
  fa amb `sys`, no amb `fs`. Va néixer dins del bloc de `fs` —és del mateix dia— i una app que demanava `sys` i no
  `fs` es trobava un userdata sense `read` ni `size`. El llançador n'era una, i la suite la va trobar.

Qui ho comprova:

| Eina | Què fa |
|---|---|
| `tools/check_permissions.py` | Llegeix tots els `.lua` de cada app —sense comentaris ni cadenes—, treu els permisos que el codi toca i refusa el manifest que no els diu, o que en diu un que no toca. `--write` escriu la resposta als manifests |
| `luabind::offers(nom)` | La pregunta sense màquina: si aquesta banda pot fer aquella taula. És la mateixa que fa el pròleg, i és la que `apps` i `run` demanen abans que cap VM existeixi |
| `apps::runs_here(entrada)` | Les dues coses alhora: que l'app nomeni aquesta placa i que totes les taules que demana hi siguin |

- Els camps desconeguts s'ignoren (per poder afegir-ne en el futur sense trencar res).
- Si hi ha un camp `id`, **s'ignora**: l'identificador d'una app és sempre el nom del seu directori,
  i un `id` que digui una altra cosa no es comprova ni es fa servir.

## L'escaneig

No hi ha cap registre d'apps desat i **no hi ha cap límit d'apps**: quan algú demana la llista
(`apps`, `ls`, `run <id>`), es torna a llegir `/sd/apps` i `/littlefs/apps`, un directori a la
vegada. Una app nova la veu la petició següent, sense reiniciar.

- El manifest es llegeix amb un **sostre** (1 KB) i se n'extreuen només les claus que el sistema
  necessita. No es construeix cap arbre JSON: `75 · Pressupost de memòria` ho prohibeix.
- Un manifest que falta, que no és JSON o que no té `title`, `entry` o `boards` **descarta aquella app i només
  aquella**; les altres es veuen igualment, i el motiu queda al log.
- El que responen `apps`, `ls`, `cat` i `run <id>` és el que hi ha al disc en aquell moment.
- Es fa quan es demana i no a l'arrencada: el temps d'arrencada no depèn de quantes apps hi hagi.

## Una app ha de saber on corre

Una app pot acabar corrent en una placa que no ha vist mai. El que li ho diu és `sys.board`, amb **el
nom que la placa té a `platformio.ini`** (`board = m5stack-atom`) o el nom propi de la placa de la
família que canvia què es pot tocar (`m5stack-atom-matrix`). Al PC, el nom és el de la placa que el
emulador ha rebut amb `--board`, i `sys.emulator` és el que diu que el maquinari de sota és fals. Una app
que toca maquinari mira això abans de res i decideix el camí; mai suposa que és a la placa on es va
escriure. El detall i les regles són a [`30 · API de Lua`](30-api-lua.md#saber-on-sexecuta).

**I hi ha cinc plaques que no tenen ni les eines per dibuixar** (0.179.9, i la cinquena des de la 1.0.20): als dos
ATOM, a l'ESP32 de DevKit, al T-Koala i a la TimerCamera el build no porta la pàgina, el lector ni les cares, i `ui`,
`canvas`, `keyboard`, `font` i `epub` no existeixen al costat de l'app (docs/30, docs/50). **El que ho diu és el manifest i
no un `if` a la pàgina** (1.0.19): una app que dibuixa porta `needs: display` (i `touch` si el vol tocar), i el `run` la
refusa **abans de fer cap màquina** amb la línia que diu què li falta (`tetris needs display and this board has not got
it`). Fins a la 1.0.18 quaranta apps portaven un `if not sys.caps().display then … return end` a la primera línia, que és
el que s'ha tret; `sys.caps().display` continua existint per a una app que dibuixa **de manera condicional** (docs/30).

**I `boards` no és només per al `run`**: és el que decideix **què porta el disc de cada placa**. El disc
d'un entorn el munta `tools/make_disk.py` amb les apps el manifest de les quals nomena **aquella placa**, i
cada carpeta del disc és un enllaç a `apps/` de l'arrel. Les apps del repositori nomenen les set plaques
(les sis del xip i la TimerCamera) o les que tenen sentit per a elles, i una que en nomena una de sola no
arriba al disc de les altres. L'emulador i les proves no són cap placa i en porten totes (docs/70, docs/80).

## Handlers d'extensió

Un manifest pot declarar `opens`: les extensions que l'app sap obrir, escrites en una sola cadena i
separades per espais (0.120.0). `"epub"`, `".epub"` i `"EPUB"` són la mateixa cosa (el sistema ho
normalitza a minúscules i sense punt); una paraula que no és cap extensió es rebutja al log i les altres
de la mateixa llista es queden. L'app obre un fitxer quan la seva extensió és **qualsevol** dels noms de la
llista, i amb quin nom l'ha oberta ho sap a `app.args.ext`.

```
open <path>          → l'extensió del fitxer tria l'app
open <app> <path>    → l'app és la que diu l'ordre
```

- El fitxer ha d'existir i no ser un directori: si no, l'ordre diu què passa i no arrenca res.
- **El camí no es talla mai en silenci.** El sostre és de **128 B**, el mateix que el sistema de
  fitxers, i un camí més llarg no arriba ni a la comprovació: el sistema de fitxers el refusa i
  l'ordre diu `no such file: <camí>`. El selector en guarda 128 B i, si algun dia una altra via li
  demana obrir un camí que no hi cap, ho diu amb els bytes que té i el màxim que accepta en lloc de
  tallar-lo (des d'`open` això no es pot veure, perquè el refús arriba abans). Un camí tallat
  arrencaria l'app amb un fitxer que ningú no ha demanat.
- Un fitxer sense extensió no s'obre: **no hi ha handler per defecte**, i endevinar-lo seria pitjor
  que dir-ho.
- Si cap app declara l'extensió: `no app opens .txt`.
- Si **més d'una** la declara, el sistema **pregunta**: treu la llista numerada i espera un número.

  ```
  more than one app opens .txt:
    1) txt
    2) txt2
  which one? (1-2)
  ```

  - El número tria l'app. **Es pregunta sempre**: no es recorda cap tria, perquè una resposta
    desada amaga l'altra app i no hi hauria manera d'arribar-hi des del selector. Qui vulgui una
    app concreta la nomena, i així no es pregunta res.
  - Qualsevol altra cosa que no sigui un número vàlid cancel·la (`cancelled`) i no arrenca res.
  - `open <app> <path>` sempre mana: no pregunta mai.
  - El número és **la posició a la llista que s'acaba de veure**, no un identificador estable. La
    llista surt en **ordre de directori**, no alfabètic: si s'hi afegeix una app, els números poden
    canviar. Per això el que mana sempre és `open <app> <path>`, que no depèn de cap ordre.
- L'app rep el fitxer a `app.args` (`path`, `ext`, `source`) i sap qui és amb `app.id`. Si el manifest
declara `opensArgs`, la línia d'aquells commutadors arriba a `app.args.flags`, i el sistema no la llegeix
(0.120.0, docs/30).
- L'escaneig no es fa en arrencar sinó quan es demana, i per això una app nova amb el seu `opens` ja
  funciona sense reiniciar.

Quan es vol obrir un fitxer (des del prompt amb `open <camí>`, o perquè una altra app ho demana):

| Handlers per a l'extensió | Què passa |
|---|---|
| Cap | Error: «cap app sap obrir `.xyz`» |
| Un | S'obre directament |
| Més d'un | **Es pregunta**: llista numerada a la consola, cada cop que es demana |

La pregunta es fa sempre i no es desa enlloc: una tria recordada faria que l'altra app fos
inabastable des del selector. `open <app> <path>` és la via per anar de dret a una app.

L'app que s'obre rep `app.args = { path = "/sd/llibres/un.txt", ext = "txt", source = "open" }`,
amb el camí **tal com escrit** (el de l'exemple és un que l'app pot llegir: la targeta o un lloc
seu). `source` val `"open"` quan la obre el prompt o una altra app, i `"sleep"` quan torna d'un son
de qui gairebé es va desar la feina. El camí no es tradueix per a l'app: `/res` vol dir el `res/` **de
l'app**, o sigui que `open res/x.txt` troba l'app per l'extensió i després l'app no pot llegir el
fitxer, perquè el `/res` que veu és el seu (docs/70).

## Cicle de vida

Totes les funcions són opcionals. Si existeixen, es criden en aquest ordre:

| Funció | Quan |
|---|---|
| `on_load()` | Després de carregar l'entry i abans d'obrir res |
| `on_open(args)` | Quan l'app passa a tenir el port (o rep un fitxer) |
| `on_event(ev)` | Quan el sistema té una cosa a dir-li. **Avui una de sola** (0.189.23): `{kind = "apps", what = "install"|"remove", generation = n}`, la llista d'apps ha canviat sota la pàgina (més avall, i docs/30) |
| `on_alarm(id, payload, meta)` | Quan venç una alarma seva |
| `on_button(kind, held_ms, key)` | Quan es prem una tecla (docs/30) |
| `on_light()` | Quan un moment del sistema s'acaba i el llum torna a ser de l'app, perquè el torni a pintar si durant la interrupció ha canviat d'idea (docs/30) |
| `on_resize(width, height)` | Quan la vista de l'app és una altra: una rotació (`ui.rotation`), un `ui.resize`, **la pantalla sencera o la tornada** (`ui.full_screen`, i els tres tocs que la desfan, que fa el sistema, 0.136.0) o un canvi del sistema. El canvas és **nou i blanc** i el sistema no sap què hi va: tornar a dibuixar és de l'app (docs/30, docs/46 D1, docs/50) |
| `on_pause()` | Abans de tancar-se per deixar pas a una altra app |
| `on_save()` | Just després de `on_pause`; bon moment per escriure l'estat al disc (`fs.data`) |
| `on_close()` | Últim, abans de destruir la VM |

Si una app no declara `on_open`, s'executa el cos de l'entry i prou: és la manera curta d'escriure
una app.

**Què es crida avui (14/11)**: `on_alarm`, `on_event` (una sola mena: la llista d'apps), `on_button`, `on_light`,
`on_resize`, `on_pause`, `on_save` i `on_close`. Els tres de comiat es
criden abans de tancar una app, tant si la tanca un `raise` com si la treu la persona amb ESC o
`!!exit`. `on_load` i `on_open` encara no existeixen. Cap ganxo no pot esperar: es criden
entre dos torns del nucli, amb la coroutine de l'app suspesa.

`on_event`, `console.on_data` i les lectures directes (`console.read_line()`) són **excloents dins de la
mateixa app**: o l'app és dirigida per esdeveniments, o rep els trossos amb `on_data`, o llegeix ella
mateixa. Fer-ho tot alhora fa que no se sàpiga qui es queda la línia.

## Les apps portades del projecte del paper (0.121.0)

Les apps que venen del projecte germà —`calculator` (0.121.0), `about` (0.122.0, amb la llista de
biblioteques a 0.124.0) i `timeclock` (0.125.0) fins avui— es porten amb **la pantalla i el comportament
sencers** i amb els números de l'original, i el procediment sencer —què es llegeix, com es porten les icones i
el splash, la taula d'equivalències i les trampes— és a
[`45 · Portar una app del paper`](45-portar-una-app-del-paper.md). Les tres coses que més han costat, i
que val la pena tenir aquí a mà:

- **Les mides de la lletra es demanen en píxels de línia, no en passos.** El paper fa servir quatre
  mides de la seva tipografia —`small` **33 px**, `body` **43**, `title` **57** i `big` **82** de
  línia, a `lib/gfx/fonts/fonts.h` d'allà— i aquí un pas de la cara val **onze** píxels de línia amb
  la negreta del disc i **set** amb la taula del flash. Escriure el pas directament deixa la pàgina a
  la meitat de mida a la placa (el cas de la calculadora, 0.121.1): el que es fa és
  `scale_for(px)` → `math.floor(px / ui.line_height(1) + 0.5)`, i així la pàgina fa la mateixa mida
  física a les dues bandes (docs/30).
- **No hi ha `visible`: una pantalla es construeix i es torna, no s'amaga.** Una app de dues pantalles
  —una portada i un detall— dona el control de la que marxa amb `release()` i construeix l'altra; els
  fills se'n van amb el pare i `release()` no compon el que marxa, o sigui que no queda cap fantasma
  a sota (docs/30, docs/90).
- **Un `ui.label` no parteix les línies**: un text que no hi cap s'acaba amb `...`. Una app que ve
  amb paràgrafs els parteix ella mateixa amb `ui.text_width`, que és la mateixa mesura amb què el
  label dibuixa. **I la pàgina és de l'app sencera**: els controls pinten dins del seu marc, o sigui
  que l'aire del voltant es queda amb el que hi havia al vidre —el dibuix de l'arrencada— si l'app no
  fa un `ui.clear(15)` abans de construir la pàgina.

## El primer joc escrit aquí: el Mines (0.190.76)

L'amo: *«canviem de tema: Fes un joc "Minesweeper"»*. `apps/minesweeper` és un camp de nou per nou amb deu mines, i el
joc sencer cap en set-centes línies de Lua: un toc obre una casella, una premsa llarga hi posa una bandera (o el
commutador de la franja, per a qui no vulgui esperar un segon), i **tocar un número que ja és obert obre el que li
falta** quan les banderes del voltant són exactament el número —el *chord* de tots els buscaminas—. Guanya qui obre
totes les caselles que no són mina, i les mines es marquen totes soletes en aquell moment: una bandera en una casella
equivocada **no** impedeix guanyar, perquè una partida que no es pot acabar perquè una bandera és al lloc dolent és una
partida que una persona deixa de jugar.

**El primer toc d'una partida és segur** (0.190.76): les mines no són al camp fins que un dit obre la primera casella,
i llavors es reparteixen fora d'aquella casella i de les vuit del voltant. És l'única manera que la primera tirada no
perdi en un camp on la persona no ha vist cap número encara; el preu és que el camp no existeix fins al primer toc, i
per això el `save` desa també `placed` —una partida desada abans del primer toc no té mines i no n'ha de tenir—.

**El camp és dada i el commutador és forma** (docs/45): les tres taules de 81 caràcters —la mina, l'oberta i la
bandera—, més `placed`, `over` i `won`, són a `fs.data('game.txt')`, que una partida ha de sobreviure a un apagat; el
bloc `state` dels 1024 bytes només guarda `flag=0|1`, que és què vol dir un toc en aquesta pàgina. El fitxer comença
amb `9` i `10` —la mida del camp i les mines— i un fitxer d'un altre camp és una partida nova i no una pàgina amb els
números equivocats.

**Es pinta casella a casella i amb un sol `present`** (docs/30, docs/92): el tauler no viatja, o sigui que un toc
pinta les caselles que han canviat (`dirty`, que és el que torna `openCell` i `chord`) en la qualitat que neteja i prou;
la pàgina sencera es torna a pintar quan canvia la forma (una mida nova del vidre, un «New»). La bandera són cinc
rectangles i cap dibuix —el pal, el drap en tres graons i el peu—, i els números van amb la tinta grisa de la cara,
que al paper es llegeix igual que la negra i deixa la negra per a la bandera i les mines.

**Dues coses les va ensenyar la pàgina del Paper i no el codi** (0.190.76, mirant el `--dump`):

- **El fill d'un control es col·loca dins del control, i `place` d'un fill compta des del seu marc.** La paraula «Flag»
  es col·locava amb la x de la pàgina i sortia fora del commutador, on el control la retallava: a la pàgina es veia el
  dial amb la seva càpsula i **sense la paraula**, i el codi era correcte tret d'aquest número. És el que diu
  [docs/30](30-api-lua.md) i el que la pàgina va dir.
- **La línia del peu té tota l'amplada de la pàgina i no la del tauler**: un `ui.label` que no hi cap acaba amb punts
  suspensius, i el peu d'aquest joc és l'única cosa que explica què fa un toc i què fa una premsa llarga. Amb l'amplada
  del tauler quedava en «Tap to open, hold a second to f…», que no diu res; amb l'amplada de la pàgina hi cap sencera.

**Un joc també ha de poder-se mirar sense jugar-lo** (docs/45): `run minesweeper keys` diu la geometria que ha sortit
del `measure` —la casella, el tauler, el botó i el commutador— i `run minesweeper full` aixeca un camp acabat de jugar
—una mina cada set caselles i tot el que no és mina obert, que és la victòria— per veure els números, les banderes i el
peu d'una partida guanyada en una captura, que és com es va trobar el peu tallat.

**La icona és una mina dibuixada** (0.190.76): `res/icon-source.png` és el dibuix de 448 × 448 —la bola amb les vuit
puntes, la llum i el terra— i `res/icon.png` en surt amb `tools/make_icon.py` a 94 × 94, com la de la resta del disc
(1 289 B).

## El mapa: els trossos de l'OpenStreetMap a la targeta (1.0.10)

L'amo: *«Fes una app que obtingui els tiles de OpenStreetMap, vull una app completa de GPS. Els tiles es guarden a l'SD i si cal,
converteix-les al format mes adequat per carregar ràpid de l'SD»*, i després ho va precisar: *«quan he dit "vull una app completa de
GPS" volia dir de navegació. L'app pot usar GPS, pero es opcional, per defecte, posa la posició a plaça catalunya»*. `apps/map` és la
pàgina del món **per navegar**: un tros de mapa, l'escala del costat, la marca de la persona amb el rumb, i fins a quatre números a
sota —on ets, com vas, on vas i què hi ha a la targeta—. **No és la pàgina del cel**: això és `apps/gps`, que diu la qualitat de la
posició i el mapa del cel (docs/30).

**Navegar és un doble toc** (1.0.10): el punt que es toca dues vegades es queda com a destinació, la marca es gira cap allà i el peu
diu la distància en línia recta i el rumb (`> 1.2 km NE`), i a menys de vint-i-cinc metres diu `you are there`. Un altre doble toc
damunt la mateixa destinació la treu. La distància és la de la semiesfera i el rumb el de la loxodromia —els de tota la vida, i no una
recta en graus que a la latitud de casa es queda curta—, i la línia del mapa va a punts perquè una línia sencera es confondria amb un
carrer. **No hi ha rutes per carretera**: això és un rumb i una distància, no un navegador que et diu on girar, i el motiu és que les
rutes es demanen a un servidor i aquesta pàgina només demana dibuixos (docs/30, docs/40).

**El receptor és opcional, i el manifest ho diu** (1.0.10): `needs` és `display` i `optional` és `gps`. Sense receptor —o sense fix
encara— la pàgina s'obre a la **plaça de Catalunya de Barcelona** (41,387 °N, 2,170 °E, el lloc on camina l'emulador), el peu diu el
nom del lloc en comptes de les coordenades, i el rumb i la distància es compten des del mig del mapa, que és el que el dit ha deixat.

**El cau dels trossos és del sistema** (1.1.30, l'amo: *«Converteix el mapa en un control UI, i l'app Map l'utilitza. Així el
redibuixat podrà fer-se en C++ més ràpidament»* i *«TOTS els controls MapUI comparteixen el caché de l'SD»*): el mapa és `ui.map`
(docs/30 § el mapa) i el dibuix —els trossos i tot el que hi va a sobre— és una crida de C++ (`kernel/mapview.cpp`). Els trossos que
s'han pintat es queden **descodificats** en un cau de trenta forats a la memòria que no és el heap, i el cau és **de tots els mapes de
totes les apps**: el que una pàgina ha llegit una vegada, una altra no el torna a llegir. La targeta només es llegeix pel que no hi és i
**el que s'ha baixat no s'esborra mai**. **La pàgina no hi posa cap tros a la memòria ni cap bloc de sessió**: el que li queda és
demanar `map:missing()` i baixar-ho.

**El mapa no segueix el dit, i el motiu és el bus** (l'amo: *«el drag es un error no havía pensat que el panell eink i el panell tàctil
comparteixen bus... posa'l deshabilitat per defecte»*): el control pot moure el paper a cada frame i pintar-lo amb la passada ràpida (`du`),
i es va mesurar a l'emulador —quatre passades de 267-349 ms en un drag d'1,3 s—, però el **GT911 i el panell de la tinta pengen del mateix
bus**: pintar mentre el dit camina és escriure al vidre i preguntar al tàctil alhora. O sigui que a la placa el dit camina sense que es pinti
res i **el mapa es mou quan el dit marxa**, amb una sola passada neta, com abans del control. És una constant de la pàgina
(`kFollowTheFinger = false`, docs/30 § el mapa): una altra placa amb dos busos la pot girar.

**La roda dentada porta al cau, i allà es pot buidar** (1.1.31, l'amo: *«un botó amb roda dentada que porta a una nova vista amb l'opció de
purgar tot el caché del mapa»*): el quadre de baix a l'esquerra obre una **vista** de la pàgina —una pàgina a sobre, `app.view_push`, amb
la fila que ho esborra i la que torna— que diu quants trossos hi ha a la targeta i quants al cau de la memòria, i la fila **purga els dos**:
recorre `tiles/<capa>/<z>/<x>/` esborrant els `.ics` i buida el cau de la memòria pel control. És l'única porta que esborra trossos, i és
explícita: la regla de sempre és que el que s'ha baixat es queda (docs/30, docs/70). El pessic torna a ser del sistema mentre la vista és
oberta —allà no hi ha res a fer més gran— i la vista es deixa amb la fila, amb el pessic o amb els tres tocs.

**I el botó de les capes és un menú del que hi ha a la targeta** (1.1.31, l'amo: *«un altre botó a la dreta, sobre el mapa, sota els botons
"+" i "-" amb el botó layers… i amb aquest botó surt un menú contextual de text amb la llista de layers disponibles»*): el quadre dels tres
rombes obre una llista de text amb les **carpetes de `tiles/`** —la capa d'aquesta pàgina és la carpeta—, la que s'està mirant va marcada
amb `*`, i triar-ne una és canviar de carpeta i desar-ho amb la resta de la vista. Una carpeta que no és un nom (`15`, que és un zoom de la
forma vella de la targeta) no surt al menú (docs/30, docs/45).

**I les capes són del servidor, no només del que hi ha a la targeta** (1.1.52, l'amo: *«et vaig demanar que posessis les capes del
servidor»*): el menú és **la taula de la pàgina i les carpetes que hi ha**, o sigui que una capa que encara no s'ha baixat mai hi és igualment i
la seua carpeta es fa en triar-la. Les tres que es poden demanar **sense cap clau** són `ink` —l'OpenStreetMap corrent, `tile.openstreetmap.org`,
`gamma` 3—, `hot` —l'humanitari, `a.tile.openstreetmap.fr/hot`, el mateix to— i `topo` —l'OpenTopoMap, `a.tile.opentopomap.org`, que ja ve
fosc i es converteix amb `gamma` 0,7—; els que volen una clau d'API (el Toner de Stamen, els de CARTO) **no hi són**: un mapa que demana un
compte no s'obre a la placa. **Cada capa porta el seu crèdit** (el de l'OpenStreetMap és ODbL i el del topogràfic és CC-BY-SA) i **la taula
de capes és del control** (12/12): l'app les demana amb `map:layers()` per fer-ne el menú i el crèdit el posa el mapa sol amb el de la
capa que es mira, o amb el camp `credit_text` quan la pàgina en vol un altre (docs/30, docs/40).

**I el que s'ha baixat no s'esborra mai** (l'amo: *«mai esborris de l'SD el que s'ha descarregat... sempre que el tile s'hagi descarregat i
guardat sense incidents»*): no hi ha cap sostre ni cap expulsió del disc, i el que el cau deixa anar és **memòria** i no fitxers. L'únic
fitxer que aquesta pàgina esborra és un que **no té la mida d'un tros** —una descàrrega que va quedar a mitges— o un que s'ha demanat i
no ha arribat; i un tros que el descodificador no pot pintar es pinta directament del fitxer i es queda a la targeta.

**Els trossos només es demanen quan es veuen, i això és una regla i no una optimització** (docs/30 § `http`): el servidor de
l'OpenStreetMap dona els seus trossos sense clau i demana a canvi que el client digui qui és i que no se'ls emporti tots. Per això
la cua és **la del que es mira** —el tros més a prop del mig primer—, se'n baixa **un per torn** i no n'hi ha cap de per endavant
que segueixi el dit. Un `403` o un `429` paren la cua mig minut i es diu al peu; un `E_NONET` també, perquè la ràdio es pot encendre
amb la pàgina oberta i tornar-hi no costa res.

**I els que falten passen per una cua que és del control i no de la pàgina** (12/12, l'amo: *«això ho ha de fer el control, no lua, lua
només mostra un mapa i la barra d'abaix. La resta es tot el controlUI map (les dades de la barra d'abaix s'obtenen del control)»*):
`kernel/mapview.cpp` té la cua, l'ordre, la xarxa i el disc, i una pàgina només diu la seua vista i crida `map:pump()` **una vegada per
torn**. La prioritat es calcula **a cada pregunta** amb el mig de la vista: **la corona del mig primer i les corones cap a fora**, i dins
d'una corona la distància (una espiral sobre la graella, no un ordre de lectura); el que és d'una altra vista va darrere dels d'ara i el
d'un altre zoom al darrere de tot. **La cua té un sostre (64)** i, quan és plena, **el pitjor se'n va** per deixar lloc a un de millor que
arribe després. Un «més tard» (la ràdio apagada, la targeta plena) torna el tros a la cua; un «no» definitiu no s'insisteix dins de la
mateixa encesa, i la franja —que llig els números que `pump()` torna— diu quants queden (`0 of 12 tiles on the card (3 pending)`).

**I el look-ahead és una corona** (12/12): quan la vista ja està servida, la cua rep els trossos de la corona que envolta el que es veu
(`kLookAhead = 1`), **una vegada per vista**, que és el que fa que un dit curt trobe el mapa ja fet. La corona **va sempre darrere del que
es mira**, i no s'hi torna a entrar dins de la mateixa vista. Un tros que ja és a la targeta **no es demana mai més** (la cua pregunta
`vfs::stat` abans de baixar res). **Una corona i prou**: és el *short-range look-ahead* que la política del servei deixa, i el número és
una constant (es va provar de dues franges més i l'amo va dir *«baixa-ho a 1 franja millor»*), o siga que no puja tot sol.

**I un tros de la corona no fa repintar la pàgina** (12/12, l'amo: *«tinc la sensació que refresca massa, sobretot quan baixa tiles
fora de la vista»*): the look-ahead and the tiles of a view that has gone are fetched and packed like any other —la pàgina no ho veu—,
o sigui que `map:pump()` només diu `arrived` quan el tros era **dins del que es mira**; abans, cada un dels díhuit trossos de la
corona era un repintat de la pàgina sencera a `gl16`, mig segon de flaix per una cosa que no es veu (docs/30, docs/85).

**I allò que ningú no mira es llança** (1.1.52, i això és la política del servei i no un gust): `tile.openstreetmap.org` **no permet**
demanar trossos que la persona no està mirant —*«pre-emptive fetching of tiles other than those a user is actively viewing»*—, i el que
sí que deixa és el *look-ahead* curt d'un navegador. Per això un tros pendent d'una vista que ha marxat **només es guarda si el canvi és
d'una pantalla o menys** —un dit que es mou dins de la mida del mapa—; un swipe més llarg, el zoom o la capa **buiden la cua**, perquè ja
no ho mira ningú. Amb la política a la mà, el que aquest control compleix: **l'adreça exacta**, un **User-Agent** que diu qui és
(`hal::kWhoAsks`, amb l'enllaç del projecte), **l'atribució** al cantó del dibuix (i la de cada capa al seu torn), **cau a la targeta que
no torna a demanar res**, cap capçalera `no-cache`, una sola connexió i un tros per torn, i **retrocés** quan el servidor diu 403 o 429
(30 s) (docs/30, docs/40, docs/70).

**El tros que arriba es converteix una vegada i el PNG se'n va** (1.0.10): la baixada deixa `…/tiles/ink/<z>/<x>/<y>.png`, el sistema el
passa a `ICS1` de quatre bits amb `fs.pack` —`…/tiles/ink/<z>/<x>/<y>.ics`, trenta-dos kilobytes— i el PNG s'esborra. El que es llegeix
després de la targeta és **el que el vidre pren**, o sigui que pintar el mapa és una còpia i no un inflat per cada tros i per cada
pintada. La porta és del sistema perquè descodificar, escalar i empaquetar no és cosa d'un fitxer de Lua, i el que l'app decideix és
**on** va el dibuix i de quina mida (docs/30 § `fs.pack`, docs/46).

**I amb quin to, que és el que fa que el mapa es llegeixi** (1.0.12, l'amo: *«L'app Maps mostra els tiles molt clarets i poc definits...
es pot demanar al servidor de tiles que mostri altres colors?»*). **El servidor no té cap color a demanar**: `tile.openstreetmap.org`
serveix un sol estil raster i sense cap paràmetre de paleta, i el mateix tros de la plaça de Catalunya demanat als altres que es podrien
fer servir ho diu tot —l'humanitari queda **igual de pàl·lid** en setze nivells, l'OpenTopoMap surt **gairebé negre** perquè el seu bosc i
el seu sòl són foscos, i el Toner de Stamen i els de CARTO **volen una clau d'API**—. El que sí que és a les nostres mans és **la corba**:
el paper de l'OpenStreetMap és **242 de 255** i un edifici **213**, o sigui els nivells catorze i tretze de setze, i per això el mapa és
un rentat. `fs.pack` accepta una **gamma** i el mapa li passa **3**: l'edifici baixa a set o vuit, l'aigua a vuit, i el paper i la tinta
es queden on eren. **La mirada és una carpeta** (`tiles/ink/`) i no un número al fitxer: el que ja hi ha a la targeta es queda com va
arribar —no s'esborra mai el que s'ha baixat— i els dos dibuixos no es barregen (docs/30, docs/70).

**On viu**: a `/data/map/tiles/…`, i `/data` segueix el disc preferit, o sigui que amb una targeta els trossos són a la targeta i
sense targeta són al flaix (docs/70). El peu diu sempre on són, perquè una targeta que no hi és i un flaix petit no s'assemblen. **El
disc és la condició de la baixada**: per començar-ne cal un megabyte lliure i per seguir mig, i qui no hi cap ho llegeix en comptes
de trobar-se la targeta plena.

**El dit i el zoom**: un arrossegament mou el mapa i apaga el seguiment, **els dos dits el fan més gran o més petit** —i per això la
pàgina demana el pessic per a ella (`touch.pinch_close(false)`, 1.1.28): el gest era del sistema i volia dir «tanca», o sigui que
s'allunyava amb els quadres i es tancava amb els dits; ara cada quaranta píxels que s'obren o es tanquen són un pas de zoom i la
pàgina diu el pas al registre (`map: pinch +1, zoom 17`)—, els dos quadres del
cantó són el `+` i el `−`, el quadre de la diana torna a posar la persona al mig (i diu, ple o buit, si el mapa la segueix), un toc
a qualsevol altre lloc també hi torna, i un **doble toc** fixa la destinació. El mapa només es repinta quan la persona el mou o quan la posició se n'ha anat més de
vint-i-vuit píxels, i la franja de sota només quan les seves tres línies canvien: el paper és de tinta i el que diu el mateix no es
torna a pintar (docs/30, docs/85). **I la franja que canvia no ha de fer flaixos** (1.1.22, l'amo: *«al emulador es un desastre!»*):
es repinta cada **cinc segons** —no dos— i amb **`gld16`**, que neteja, aterra al nivell i no fa cap parpelleig (47 ms per passada,
mesurats a l'emulador, i el mateix mode que la banda del teclat). La posició es diu amb **cinc decimals i no set**: el setè és un número
que es mou mentre el receptor està quiet, o sigui una franja repintada cada dos segons per una xifra que ningú no pot llegir.
**I la franja es pinta ella i prou** (12/12, l'amo: *«soluciona-ho»*, amb el registre a la mà): escriure un camp d'un control
**l'invalida**, i `sync_the_map()` escriu la marca de la persona, que es mou cada segon; com que es cridava a cada torn, el control
quedava brut sempre i la primera pintada que arribava després —la de la franja, cada cinc segons— s'emportava la pàgina sencera:
`paint 0,0 540x892 mode 5 gld16`, quasi un segon de panell i la meitat del mapa reescrit per una línia de text. Ara la sincronització
va on ha d'anar, dins del pintat del mapa, i el registre diu `paint 0,788 540x104 mode 5 gld16`: la franja i res més (docs/30, docs/50).

**I per anar-hi pel nom, que és el que faltava** (1.1.22, l'amo: *«L'api de OpenStreetMap permet cerques per nom de carrer? podríem
implementar una caixa de cerca a dalt...»*): **sí**, i el servei és el **Nominatim** —el cercador del projecte, no el servidor de
trossos—, que dona una llista de llocs amb les coordenades i amb el poble de cada un. La caixa és a la capçalera, entre el quadre de
la diana i el `+`/`−`, dins d'**una càpsula de vores arrodonides** amb la lupa a l'esquerra (l'amo: *«El botó de la lupa es per fer la
cerca. No es veu perqué no te fons, fes una càpsula amb vores arrodonides al voltant de la caixa de cerca i la lupa»*, i després
*«la cápsula ha de ser mes llarga que la caixa de text, es veu solapat. pots fer les vores menys rodones?»*). La càpsula es pinta al
mapa —**primer la tinta de la forma sencera** (dos rectangles i quatre discs, que és com es fa un rectangle de cantonades rodones amb
les primitives d'un canvas) i després el paper endinsat dos píxels, el mateix truc que el marc rodó d'una caixa de text— amb el radi a
**un terç de l'alçada** i no a la meitat: així les cantonades són cantonades i no un tub. I la caixa de dins va **sense vora pròpia**
(`framed = false`) i **amb deu píxels d'aire a la dreta**: una vora dins una altra vora són dues caixes, i el que s'ha de veure és una
sola forma amb la càpsula més llarga que la caixa. La lupa hi és perquè una caixa buida no diu a ningú què hi va.
**El 13 del teclat demana la cerca, i la lupa també** —quan ja hi ha un nom escrit—, i el que en surt és un **desplegable** de fins a
cinc files: el nom gran i, a sota, **el poble i el país** on és
(`Barcelona, España`), perquè un nom de carrer tot sol no diu on és i dues places de dos pobles es poden dir igual. Un toc a una fila
obre el mapa allà a **z16** i plega la llista; un toc fora seu la plega i no fa res més —el dit que tanca un desplegable no prem el
que hi havia a sota—; i el nom triat es queda a la caixa.

**I el lloc que es troba es marca al mapa** (1.1.27, l'amo: *«pot senyalar el carrer amb una linia que el recorri quan es busca un, o
marcar la posició exacta quan demanin una adreça concreta? … OpenStreetMaps ens pot fer el servei?»*): **sí que el pot fer**, i són dues
coses.

- **La gota**, al lloc exacte: un disc amb la punta a sota i **una anella de paper** entre la vora i la tinta, que és el que fa que es
  vegi sobre un carrer fosc o sobre un edifici. Es dibuixa amb les primitives del canvas (un disc, un triangle de files i un forat de
  paper al mig) i no amb una imatge, o sigui que no costa res al manifest.
- **La línia del carrer**, quan el que s'ha trobat és un carrer: una segona pregunta al Nominatim amb **`polygon_geojson=1`** torna la
  forma de cada `way` que porta aquell nom —una `LineString` amb els seus punts— i el mapa les dibuixa **damunt dels trossos**, amb una
  passa de paper de nou píxels a sota i la tinta de quatre a sobre, que és el que fa que la línia es llegeixi sobre el mapa i no es
  confongui amb un carrer. Els trossos que es toquen **s'enganxen** (trenta metres) i el zoom és el que fa que el carrer hi càpiga
  sencer.

**El que el servei dona i el que no — i per què el carrer sortia tallat**: un carrer de l'OpenStreetMap **no és un sol camí** sinó molts
`way` amb el mateix nom, un per illa de cases, i el Nominatim **no els dona tots**: demanant quaranta resultats, «carrer de balmes» torna
**vint trossos i noranta-un punts**, i els que falten són al mig. O sigui que la línia s'aturava a cada forat i el carrer es veia a
trossos (l'amo: *«les linies no recorren tot el carrer... perqué?»*). El que es fa és **enganxar dos trossos quan la punta d'un és a prop
de la de l'altre i el forat va en la mateixa direcció que els dos** —dos-cents cinquanta metres i quaranta-cinc graus, que és una illa de
cases en una ciutat en reixa—, i el que es dibuixa al forat és el carrer que hi ha sota i no una recta entre dos carrers qualsevol: els
vint trossos queden en **vuit línies** i el carrer es llegeix seguit de Vallcarca a l'Eixample. **L'Overpass —el servei que dona tots els
camins d'un nom— no s'hi fa servir**: el seu punt públic respon **502 «at capacity»** a qui el crida des d'una app, i el que el projecte
demana és no abusar de res. I el que **no hi cap** en els setze kilobytes d'una resposta (una ciutat sencera, que és un `MultiPolygon` de
tres-cents vint-i-sis kilobytes) **no es dibuixa**: queda la gota, que és la resposta a la pregunta que s'ha fet.

- **La petició la fa el bucle i no el ganxo de la caixa** (el mateix camí que la baixada dels trossos): el ganxo només diu quin nom
  s'ha demanat i el bucle el pregunta, espera la resposta i refà la llista. **El rellotge del servei es respecta**: la recepta del
  Nominatim demana un agent que digui qui ets —la placa ja l'envia a cada petició—, **una petició per segon com a molt** i res massiu,
  i la pàgina espera el que falti (`kSearchWaitMs`, 1,2 s) abans de preguntar.
- **Les respostes es llegeixen sense cap arbre de JSON** (`json.get_string`, docs/30): amb `addressdetails=1` cada resposta porta la
  seva adreça a dins, i els objectes es recorren amb `%b{}`, que s'emporta un objecte sencer amb el que té a dins. El poble és el
  `city` (o `town`, `village`, `municipality`, `county`) de l'adreça, amb el `country` al darrere; quan l'adreça no en té —una costa,
  un país— es veu darrere del nom a `display_name`.
- **Un control damunt d'un canvas només es dibuixa quan la seva caixa és bruta**, i el mapa es repinta sencer quan arriba un tros: la
  repintada del mapa **demana la caixa i la llista al mateix `present`** (`a_new_map`), i sense això el dibuix tapava la capçalera (es
  va veure a l'emulador).
- **El nom escrit és forma de la vista** i va al `state` (la forma puja a `v3`, docs/30 § la sessió `state`): una cerca a mig escriure
  no es perd en canviar de zoom ni en tornar d'un son.
- **Els ganxos d'una pàgina van ABANS del seu bucle i no després** (1.1.22, i és el defecte que va fer que la franja quedés sota el
  teclat): a Lua una app és un tros de codi que corre, i un `function on_resize` escrit **darrere** d'un `while true do` **no s'arriba a
  definir mai**, perquè el tros no hi passa. La banda del teclat la pinta el sistema **fora de la vista**, o sigui que una pàgina que no
  contesta el redimensionat es queda amb l'alçada del vidre i les seves files de baix —la franja del mapa— passen sota les tecles
  (l'amo: *«el teclat està fora de la vista de l'app. No pot quedar solapat!!»*). Ara la pàgina diu la seva mida al registre
  (`map: the page is 540x892`, i `540x636` amb la banda de dues-centes cinquanta-sis files) i el `gps` tenia el mateix forat.
- **El 13 del teclat és una tecla I un toc a la pàgina** (1.1.22, i és el que va fer que la llista no es veiés mai): la banda és **fora**
  de la vista però el gest arriba igual a la pàgina, i la pàgina el llegia com un dit sobre el mapa —tancava la llista que acabava
  d'arribar, just després d'haver-se demanat— (l'amo: *«polsar intro al teclat o picar a la lupa no mostra resultats»*). Ara el que s'ha
  tocat mentre la pàgina esperava la resposta, o mentre es triava una fila, **no és un toc del mapa** i la cua de gestos es buida.
- **I una cerca que no troba res ho diu on anirien les respostes** (1.1.22): la llista és d'una fila amb la frase —`no place is called
  "qqqq"`, o `the search did not answer: …`— i no només la línia petita de la franja, perquè la persona mira la càpsula i no el peu
  (l'amo: *«si no hi ha resultats ha de dir-ho»*). Aquesta fila no té dit: una frase no és un lloc.
- **Amb el teclat a sobre la pàgina espera** (1.1.22, l'amo: *«La barra de baix de l'app map es refresca massa sovint i MOLESTA mentre
  s'usa el teclat, mentre el teclat està actiu l'app està EN PAUSA»*): la banda del teclat **no atura l'app** —el sistema només atura el
  torn de l'app sota una targeta seva, i una pàgina que s'escriu ha de contestar cada tecla—, o sigui que la pàgina s'atura ella: amb la
  banda a sobre **no es refresca la franja cada dos segons ni es repinta el mapa**, i l'únic que es mou és la caixa on s'escriu (el
  sistema la compon en un present petit seu). El que s'ha demanat mentrestant no es perd: `view.dirty` es queda escrit i el primer torn
  després de la banda fa **una sola passada** sencera. Mesurat a l'emulador: deu segons amb la banda a sobre són tres pintades de la
  caixa (`114,14 346x40`) i **cap** de la franja (`0,532 540x104`); en marxar, una pàgina sencera de 892 i prou.
- **I la cerca va trobar un número que no existia**: la línia que diu que un fitxer de tros no té la mida d'un tros feia servir
  `kTileBytes`, que no s'havia definit mai, i aixecava amb un `nil` en comptes de dir-ho. Un tros de la targeta fa **32 776 B** —els
  32 768 píxels de quatre bits i els **vuit bytes de capçalera** de l'`ICS1`—, i ara el número és al costat dels altres (docs/46, docs/70).

**La marca i el crèdit són de la llicència**: la marca és un punt negre amb un anell blanc i una ratlla cap a on va; el crèdit
`(c) OpenStreetMap contributors` va al cantó del dibuix, que és on el mapa és, i el peu el repeteix quan encara no hi ha posició.
L'OpenStreetMap és ODbL i els seus trossos demanen el nom de qui els ha fets.

**Una imatge de la mateixa mida és una còpia de files** (1.0.10, i la pàgina del mapa és qui ho va fer veure): el pintor d'imatges
recorria els seixanta-cinc mil píxels d'un tros de 256×256 amb una divisió i una branca a cada un —vint-i-cinc dels trenta mil·lisegons
que costava un tros, mesurats— quan el tros **ja és** l'empaquetat que el vidre pren. Ara, quan les columnes són les de la imatge i el
dibuix cau en un píxel parell, la fila va sencera amb un `memcpy`; la resta de casos fan el camí de sempre (docs/30, docs/75). L'app
col·loca els trossos en un píxel parell a posta.

**La icona és clipart i no un dibuix d'aquest fitxer** (1.0.10): el glif `map` de Font Awesome 5.15.4 amb el `map-marker-alt` a sobre
—el mapa plegat i la gota de cap per avall—, amb el contorn del negre del vidre, el cos en gris clar, el marcador en gris fosc i el
paper entre els dos, que és el mateix truc que la icona del temps fa entre el sol i el núvol. La primera versió era un dibuix de la
casa i l'amo la va refusar amb aquestes paraules: *«l'icona no està gens alineada amb la resta d'icones. No te la personlitat de les
altres»*. Es fa amb `tools/make_map_icon.py` (el mestre de 448 a `res/icon-source.png`) i `tools/make_icon.py` (els 94 que el
llançador llegeix), com les cinc marques del panell i les lletres del rellotge (docs/45, docs/92).

## Una app sense pàgina: l'arc iris del Matrix (0.179.18)

L'amo: *«fes una app de demo per l'M5Atom Matrix: Leds multicolor com l'arc iris i amb canvis de to suaus i amb
moviment»*. És `apps/rainbow`, i és **la primera app d'aquest arbre que no dibuixa res**: les dues plaques que la
poden córrer no tenen vidre, i la seva cara és el llum —vint-i-cinc WS2812 en un cinc per cinc al Matrix, un al Lite
(docs/50)—. Una app així no té `ui`, ni `canvas`, ni `font`: els té a `nil`, perquè la placa no els porta (0.179.9), i
el que fa és pintar la tira i esperar el torn següent.

- **La forma del panell surt del número de la placa i no d'una constant**: `led.caps().count` és vint-i-cinc i
  `side = floor(sqrt(count) + 0.5)` és cinc, o sigui que el mateix fitxer sobre el llum únic del Lite és un to que
  respira (`rainbow: 1 light(s) in 1 by 1`) i cap línia del codi no diu «Matrix» enlloc (docs/30).
- **Quatre camps —`bands`, `iris`, `spiral` i `rain`— i el camp el canvia el botó i només el botó**: cap rellotge els fa
  tornar (l'amo: *«el canvi d'efecte es fa només amb el botó, no per temps»*). El que hi ha és una **barreja** que comença a
  la premuda i dura **un i dos dècimes de segon** **en to i en nivell** entre el camp que es mirava i el que arriba; el to
  va **per la drecera de la roda** —la diferència es plega a ±mig gir—, i així els dos colors que es veuen entremig són
  veïns de la roda i no una mitjana terrosa en RGB. **Cada camp és una funció del rellotge de l'app** i el número que
  multiplica `t` és la seva velocitat, que **no es reinicia** quan canvia el camp: des de la 0.179.32 `kFrameMs` és **20 ms**
  —cinquanta frames per segon en comptes de vint-i-cinc— i el `t` de cada camp va **al doble**: una banda travessa el
  panell en poc més d'un segon i la cresta de la pluja el baixa cada mig segon.
- **El nivell és el sostre de la placa**: `led.caps().max` és **vint** al Matrix —vint-i-cinc LEDs de 2020 en una caixa
  tancada s'escalfen per sobre— i una rampa escrita contra 255 seria una rampa que el sistema talla sense dir res. Un
  frame és com a molt `(20, 20, 20)`, i això és el que el panell de debò ensenya.
- **Un frame és un torn, i el torn s'acaba esperant**: `sys.delay(20):await()` torna la coroutine al nucli, que és qui
  llatxa la tira a final de torn, i els vint-i-cinc llums amb dos camps i una barreja a sobre costen uns tres mil
  instructions dels vint mil que té un torn. Cap panell s'envia mig pintat (docs/20, docs/75).
- **L'únic botó és l'única cosa que canvia de camp**, i la barreja cap al següent comença amb la premuda: el que marxa és
  el camp que es mirava i el que arriba es veu sencer quan la barreja s'acaba. Es llegeix amb `on_button`, que és la
  segona de les tres maneres que dona docs/30, i dues premudes entre dos frames són dos camps.
- **I el que diu el registre és el que el cas de la suite llegeix**: `rainbow: 25 light(s) in 5 by 5, 4 fields, the button
  changes it` a l'arrencada i `[rainbow] field 2 of 4: iris` quan en canvia un.
- **Viatja a la imatge del Matrix i de cap altra placa** (0.179.19, l'amo: *«afegeix aquesta app al littlefs de només el
  Atom Matrix i l'emulador atom matrix»*): l'entorn `m5-atom-matrix` la demana amb `custom_apps = rainbow`, i el Lite —que
  no la nomena— es queda amb el sistema sol. Són **28 490 B en quatre fitxers** i la imatge mesurada és `7 files, 1 apps
  … it fits` (docs/70). Al PC ja és al disc que l'emulador obre, amb totes les altres, i la manera de mirar-la és la
  finestra del 0.179.17:

  ```
  .pio/build/emulator/program --board m5stack-atom-matrix --gui --run rainbow
  .pio/build/emulator/program --board m5stack-atom --gui --run rainbow
  ```

- **El `boards` són els dos ATOM**, i el Paper la llista i la refusa amb el motiu, com qualsevol app d'una altra placa
  (docs/40, docs/85). **I porta icona pròpia** —el panell de vint-i-cinc punts amb la roda girada en grisos— perquè és
  una app que una persona fa córrer i no una de prova amb el lunokhod.

## L'app que surt sola en arrencar (l'app «de casa», 0.119.0)

Una placa pot arrencar **dins d'una app** en lloc de deixar el prompt: és el que fa un launcher, un
rellotge o la pàgina que una persona vol veure en encendre la placa. El nom surt de tres llocs, en
aquest ordre:

1. **L'store de la placa**, que és el que escriu `cfg home <id>` (i `cfg home none` per tornar al
   prompt). És el que mana.
2. **El build**, `-D LUNOK_HOME_APP="<id>"` a `platformio.ini`: el valor per defecte de cada placa.
   Buit a tots els entorns d'aquest arbre, o sigui que una placa sense res dit arrenca al prompt.
3. Res: el prompt.

La comprovació és **on s'escriu el nom**: `cfg home` passa el nom per la porta de les apps, i un nom
que no es presenta —o que és d'una altra placa— es refusa amb el motiu. A l'arrencada, si el disc ha
perdut l'app (una targeta que no hi és, una app esborrada), el log diu `no app '<id>' on this disk`
amb `[W][HOME]` i la placa es queda al prompt: **no hi ha bucle d'arrencada**.

**No trepitja el registre de sessió**: una placa que se'n va anar a dormir dins d'una app torna a
*aquella* app, i l'app de casa només s'engega quan no ha tornat res (docs/30, docs/60, docs/90). I no
arriba cap `app.args.restore`: no ve de cap son, ve d'un arrencada.

## L'ordre de les apps al llançador (0.189.13)

Una pàgina d'inici les llista en l'ordre **que li dona la porta de les apps** (el flaix i després la
targeta, i el llançador els ordena pel nom), perquè un ordre que no depèn de res és un ordre que una
persona aprèn. **Però la persona pot demanar-ne un altre**: `cfg sort on` —i `cfg sort off` per tornar a
l'ordre de la porta— fa que el llançador dibuixi les apps **de la més usada a la menys**, amb el nom com
a desempat, i `cfg sort` ho diu; `sys.settings().sort_by_usage` és com una app ho llegeix (docs/30).

- **Qui compta és el llançador i les dades són seves**: `home_eink` guarda `id<TAB>count` per app en una
  **sessió pròpia** (`sys.session('usage', …)`, 1 024 B, que baixa a 512 o 256 si el sistema no en té
  tants), no a `/cfg` i no a la sessió `state`. Un recompte és **el que la pàgina ha après**, no la
  forma de la vista, i la regla de què va a cada lloc és la de docs/30 § «La sessió `state`»; el bloc és
  el mateix mecanisme que la caché de les icones, o sigui que sobreviu a apagar la placa i el relleu de
  l'allocator se'l pot endur quan falta memòria (docs/75).
- **Es compta al toc i no al tancament**: un llançament que falla és igualment un llançament que la
  persona ha fet, i l'app que arrenca pot quedar-se el vidre molt de temps.
- **L'ordre es decideix quan la pàgina es construeix**, no a cada toc. Un grid que es reordena sota el dit
  és exactament el que 0.154.0 va treure del llançador, i la pàgina que es veu és la que la persona ha
  triat mirar. Amb la caché calenta el recompte es llegeix **abans** del primer dibuix, així que la
  pàgina surt ja ordenada i la porta no la torna a construir.
- **Una cacera d'ids que ja no hi són** no es fa: el recompte d'una app esborrada es queda al bloc i costa
  una línia, perquè el dia que l'app torni el número torna amb ella.

**I el prompt diu el mateix ordre, amb els mateixos números** (0.189.14): `apps` llegeix la sessió `usage` de la pàgina
que compta —`session::copy`, la memòria si hi és i el fitxer si no— i llista de més usada a menys, amb el nom com a
desempat, i **escriu el número a cada línia** (`[3 uses]`); les apps que ningú ha obert van després, en l'ordre de la
porta, perquè una app acabada d'instal·lar també ha de sortir a la llista. La clau `usage` és el que el sistema en sap: el
prompt la busca **pel nom de la clau i no pel de l'app**, o sigui que una pàgina d'inici que es digui d'una altra manera es
llegeix igual (docs/30, docs/75).

**I la caché del llançador porta el número de versió** (0.189.22): cada registre del bloc `apps` desa `id`, títol, la ruta
de la icona, el número del dibuix, si el dibuix hi és i **la `version` del manifest**, i en tornar el llançador pregunta al
disc **una app per torn** (`apps.info`, una lectura de manifest per app, el mateix ritme que la cua d'una caché freda) si el
número és encara aquell. Si no ho és, la cel·la es torna a pintar amb la icona de debò i el títol nou, el dibuix es desa **al
mateix número** i el bloc queda amb la versió d'avui; el log diu `home: alpha is 0.2.0 (was 0.1.0), the picture is read
again`. Una app que canvia de versió és el cas que el bloc no podia veure: la llista de la porta és la mateixa —el nom no ha
canviat— i la icona que es veia era la d'abans. La comprovació **no torna a fer la pàgina** (una cel·la canviada és una
caixa, no el vidre sencer) i un manifest que avui no es pot llegir no esborra el registre.

**I el sistema avisa la pàgina quan la llista canvia** (0.189.23, l'amo: *«quan s'instali una app ("repo install <id>") o
s'elimini ("apps remove <id>") el sistema ha d'avisar al launcher registrat a la variable cfg home per fer-li refescar la
seva llista d'apps»*): les dues comandes deixen el canvi a la porta de les apps —el número de la llista puja i una línia el
diu, `the list changed (install squares), generation 3`— i el **bucle del nucli** el porta a l'app que `cfg home` nomena,
**entre dos torns**, amb `on_event({kind = "apps", what = …, generation = n})`. **El nom de l'app no hi va**: són quaranta
bytes de DRAM que la placa no té, el registre el diu en el moment del canvi i la pàgina no el necessita —pregunta la llista
sencera— (docs/30, docs/75). No és una notificació a la pantalla:
el sistema no té cap camí per dibuixar dins d'una app, i `ui.notification_bar` és un control que la pàgina pinta i no un
canal. El ganxo **no dibuixa i no pot esperar**: la pàgina es marca, i el torn següent torna a preguntar la llista a la
porta (`reconcile`), afegeix o treu les cel·les que han canviat i desa el bloc amb la llista nova. Si l'app que hi ha al
vidre no és la de `cfg home`, el canvi es llença i no es perd res: la propera arrencada de la pàgina veu la llista sencera.
**Per què hi és, si les dues comandes es teclegen al prompt**: perquè el prompt no és l'únic que instal·la —una app pot
demanar `sys.shell('repo install …')`— i perquè el dia que la pàgina torni a ser al vidre amb la llista d'abans, el camí
que l'ha de corregir ja hi és i està provat (docs/30).

## La línia del carregament del llançador (0.189.15)

Mentre la cua de manifests i d'icones va arribant —un app per torn—, `home_eink` dibuixa **una línia de sis píxels
enganxada a la barra del sistema** (`bar:place(0, 0)`, que és el vidre que hi ha just sota la tira del sistema, perquè la
vista d'una app comença allà) i **tan ampla com el vidre**. És el que fa un navegador quan carrega un recurs, i és el que
l'amo va demanar: *«la barra de progrés ... és massa alta, posa-la a dalt, sota la barra de sistema (enganxada), ben
fineta»*.

- **El control és el del sistema** (`ui.progress(w, 6)`), no un dibuix de l'app: si demà el sistema canvia com es pinta una
  barra, aquesta canvia amb ell.
- **El farciment és la tinta i la pista és el paper** (`fill = 0`, `track = border = background = 15`): el to de fàbrica
  del `ui.progress` és el clar de la paleta, que està bé en una caixa de vint-i-vuit píxels i **no es veu en una línia de
  sis**; una línia fosca que creix és el que una persona llegeix com «encara arriba», i són uns quants milers de píxels i no
  els cent mil d'una caixa negra (docs/50).
- **No ocupa res del grid**: comença a zero i el grid comença a `kTop` (vuit), i quan la cua s'acaba el control es dóna
  (`bar:release()`) i el forat es torna paper —**cap cel·la no es repinta**, perquè no hi havia cap cel·la a sota—. Els
  punts del paginador són del peu del grid i no d'aquesta línia.
- **Es fa servir el mateix `ui.progress` de sempre i no un control nou**: el que ha canviat és la caixa (sis píxels i tota
  l'amplada), el lloc (`0, 0`) i els dos colors del farciment.

## Una app mínima

```lua
-- apps/<id>/<id>.lua: l'app més curta que té sentit
console.print("Hola. Escriu 'sortir' i Enter.")
while true do
  local line = console.read_line()
  if line == nil or line == "sortir" then break end
  console.print("Has escrit: " .. line)
end
```

Manifest:

```json
{
  "title": "Hola",
  "author": "@lunokjod",
  "version": "0.1.0",
  "entry": "hello.lua",
  "boards": ["m5stack-atom", "m5stack-atom-matrix", "m5stack-paper", "lilygo-t5s3-epaper-pro", "ttgo-t-koala", "esp32dev"],
  "permissions": ["console"],
  "icon": "res/icon.png",
  "description": "One line out, and that is the whole app."
}
```

## Assets

| Camp | Format | Qui el pinta |
|---|---|---|
| `splash` | El que llegeixi `img`: avui **PNG**, BMP, GIF, ICO i PNM | El sistema, abans d'arrencar l'app (0.114.0) |
| `icon` | El mateix que el `splash` | El llançador `home_eink` a la seva graella (0.153.0) i, des de la 0.189.157, **`appinfo` a la fitxa de cada app**. El nom es llegeix, es comprova que quedi dins de l'app i `apps info <id>` el diu (0.120.0) |

El format `.icn` d'M5 —el que porten les apps de PaperOS, `icon.icn`— **no està documentat** fins a
tenir un fitxer de mostra i, per tant, no es llegeix: un manifest que l'anomeni queda amb un `icon`
que no dibuixa res, i no passa res més, perquè el dibuix és decoració (docs/30).

**La imatge font mana, i el splash es compon d'ella** (0.151.17): una app que vol imatge porta el
dibuix que una persona edita a `res/icon-source.png` i en treu el que el manifest nomeja amb
`tools/make_icon.py` —94×94, la mateixa mida que les altres apps del disc—, i compon el splash amb
`tools/app_splash.py`, que és el `splashgen.py` de PaperOS portat aquí. Cap de les dues coses es
dibuixa a mà: es tornen a fer amb una ordre, i la mateixa recepta dona sempre la mateixa imatge.

```
python3 tools/make_icon.py --png apps/reader/res/icon-source.png \
    --out apps/reader/res/icon.png
python3 tools/app_splash.py --icon apps/reader/res/icon-source.png --title EPUB \
    --foot lunokOS --out apps/reader/res/splash.png
```

La mida i l'aspecte del splash són els del projecte de paper —420×520, la icona a 232 px, una
ratlla, el títol, el `loading...` i un peu— perquè l'artwork és el mateix; el peu és el nom del
sistema on corre, i `--foot PaperOS` torna a donar l'original de PaperOS.

**La primera app amb icona i splash és `reader`** (0.151.17): `res/icon-source.png` és el dibuix
font de l'EPUB de PaperOS (`OLD/PaperOS/tools/icons/EPUB.png`, 448×448, escala de grisos, 2 818 B),
`res/icon.png` n'és la icona de 94×94 (1 760 B) i `res/splash.png` la composició (**223 × 451, 6 217 B** des de la
0.179.39, que la retalla al dibuix).
L'`icon.icn` d'aquella app **no s'ha portat**: el manifest nomeja el PNG, que és el que aquest
sistema sap llegir.

**`device_lock` és la pàgina del pany i la que arrenca la casa** (0.189.159): the board boots into it when `cfg lockon` is on, and
when the three taps open it, **it is the app that asks for `cfg home`** (`app.run`, without `app.exit()` after it —the exit ends
the turn before the kernel reads the wish—), because a home started by the boot would be a page behind the lock that nobody sees
and a board left at the prompt when the lock opens (docs/30, docs/60).

**I el dit llarg sobre una cel·la del llançador obre la fitxa d'aquella app** (0.189.161, l'amo: *«al fer polsació llarga a Home
sobre una app: Inicia l'app App Info amb l'app de paràmetre perquè mostri la finestra detalls directament run <id_app_info> -d
<id_app>»*): `home_eink` penja `on_long` de cada cel·la i fa `app.run('appinfo', '-d <id>')`, i `appinfo` obre aquella fitxa de
seguida en lloc de la llista.
**I des de la 0.190.271 el dit llarg obre una targeta de quatre portes** (l'amo: *«Enlloc d'info obrirem un modal amb quatre
botons: App info, Hide, Show hidden, Back»*): `App info` fa el de sempre, `Hide` treu l'app de la graella, `Show hidden` les
torna totes i `Back` (o un toc fora de la targeta) la tanca. **Les amagades viuen a la sessió `hidden`** de l'app —una línia per
id— i no al disc: no és una preferència sinó una manera de treure una cosa del mig durant una estona, i una app que no es veu bé
no es pot perdre per sempre més. Una app amagada **no és una app que no hi és**: el disc la té, `apps` la llista i `run <id>` la
comença; el que no hi és és la seva cel·la (docs/30, docs/40, docs/75). El commutador viatja com qualsevol altre (`app.args.flags`, com els `opensArgs` d'un manifest) i el
prompt el sap escriure igual: `run appinfo -d battery`, on un segon mot que comença per `-` és un commutador i no un camí i **la
resta de la línia és seva**, sense comptar-se com a mots (0.189.163: amb la partició de sempre, tres mots eren «too many words» i
la comanda no arrencava res) (docs/30, docs/40).

**I la càrrega diu el que ha costat i el que hi ha** (0.189.168, l'amo: *«Application info no diu res al log quan carrega...
m'agradaria més informació»*): the log of this page is the numbers of the card, perquè una xifra estranya al vidre es pugui
comprovar sense llegir la pàgina:

```
[I][LUA] appinfo: 19 apps read in 240 ms, 8.2 MB free of 11.4 MB (lunokOS 0.189.168 on m5stack-paper)
[I][LUA] appinfo: nope: the manifest cannot be read
[I][LUA] appinfo: no shape of a page, it starts from the beginning
[I][LUA] appinfo: the details of battery were asked for (loaded in 12 ms)
[I][LUA] appinfo: battery: 3 file(s) 4.0 kB, cache 1 block(s) 1.0 kB, data 2 file(s) 100 B, cfg 1 file(s) 4 B, 1 alarm(s)
```

La durada es mesura amb `sys.time_ms()` —la tirada, no l'hora del món—, which is what makes a page that took a second on a card
visible in the log, and the line of a manifest this system cannot read is said **once per app** and not only painted (docs/30,
docs/70).

**I la llista no porta títol i va en la lletra petita** (0.189.177, l'amo: *«l'app "Applications Info" no necesita un títol
enorme que posa "Applications" no trobes? pots aprofitar millor l'espai. Usa un tipus de lletra mes petit per la llista
d'aplicacions»*): la barra del sistema ja diu *Application Info*, i un títol de setanta-sis píxels sobre una llista de noms era
un cinquè del vidre dient el que ja es veia —la primera línia és el compte d'apps i el lloc que queda, en un pas més petit
encara—. Les files van **un pas per sota del cos**: els 33 i els 43 píxels del projecte del paper són tres i quatre passos
d'aquesta cara, i la llista era al quatre —tan gran com una frase—; el dos de la 0.189.177 va ser mitja pàgina de noms que no es
podien llegir (l'amo: *«T'has passat, ara la lletra de la llista es massa petita!»*), i amb el tres **setze apps per pàgina en
comptes de nou**. **I els botons de la fitxa tenen la seva alçada i no la de la fila** (0.189.178): amb la fila de trenta-huit,
l'etiqueta d'un botó —que és del cos— no hi cap i els tres botons de sota es pinten un sobre l'altre (docs/30, docs/45, docs/90).

**I la botiga també en porta una** (1.0.14, l'amo: *«Afegeix una splash a Moonlight, que quedi clar que es un package manager»*):
`apps/moonlight/res/splash.png`, **291 × 452**, composta amb `tools/app_splash.py` des del mestre de la seva icona amb el nom,
**`package manager`** a sota (la línia nova `--subtitle` de l'eina) i `loading...`. I la icona es va tornar a fer amb el
contorn gruixut perquè a 94 píxels els set del dibuix de la 0.200.0 eren un píxel i mig (l'amo: *«no es veu quasi per ser linies
fines»*): `tools/make_moonlight_icon.py` en guarda el pas `9-gruixut`.

**I una targeta d'arrencada per a una pàgina que llegeix manifests** (0.189.178, l'amo: *«Application info ha de tenir un splash, va molt lent carregant»*):
`res/splash.png`, fet amb `tools/app_splash.py` a partir de la seva icona —la icona, el nom i el peu del sistema, com les de
`home_eink`, `fonts` i el `reader`—. El sistema el pinta mentre la pàgina llegeix els manifests, i també quan l'obren amb `-d`:
el que el commutador estalvia és el disc, no la targeta.

**I la llista llegeix el que una fila necessita i res més** (0.189.179): a row is a name and a version, i això és `apps.info`
—el manifest que la porta de les apps ja llegeix—. Fins aquí `read_all` cridava `read_app` per a cada app, que llegeix el
manifest **una segona vegada** per a l'autor, l'entrada i la frase, recorre la carpeta de l'app, pregunta al sistema pels seus
tres terrenys i recorre la cua d'alarmes: unes nou operacions de flaix per app, o sigui unes dues-centes per pintar vint-i-tres
noms en una placa. **La carpeta, els terrenys i les alarmes es demanen en obrir la fitxa**, que és qui els ensenya, i amb `-d`
l'app que arriba ja és la que es llegeix (docs/30, docs/70, docs/75).

**I amb `-d` la pàgina llegeix aquella app i prou** (0.189.166, l'amo: *«s'ha de mostrar la vista detalls directament (sense
escanejar res mes que no sigui aquella app) i el botó "Back" ha de tancar l'aplicació»*): the switch is read **before** anything
else, the manifest and the folder of that one app are what is read —the file walk, the three grounds the system counts and the
queue of alarms, for one app— and the list of the disk is never built. **El botó `Back` de la fitxa tanca l'app** i el pessic de
gran a petit fa el mateix, perquè no hi ha cap coberta a sota on tornar; una esborrada des d'aquesta fitxa també acaba tancant la
pàgina, que és el que queda quan l'app que s'explicava ja no hi és. Un nom que aquesta placa no té (o que és d'una altra placa)
no obre cap fitxa: cau a la llista i ho diu al registre, que és el camí de sempre (docs/30, docs/40).

**`agenda`** —*Agenda*— (0.189.171) és el calendari perpetu del paper: **el mes amb un punt sota cada dia que té alguna cosa**,
el dia amb els seus esdeveniments i el formulari que els escriu, units per un avís que obre la pàgina. Els seus dos fitxers són
`agenda.lua` (la pàgina) i `events.lua` (les dades, que viatja amb l'app i el manifest no l'ha de nomenar enlloc), i els
esdeveniments viuen a **`/data/agenda/agenda.txt`**, una línia per event en el format del paper
—`AAAA-MM-DD|HH:MM[-HH:MM]|R|títol|nota`— perquè el fitxer es pugui llegir i editar amb qualsevol eina. El punt del calendari
és **`ui.month.marks`**, que va néixer per a aquesta pàgina (docs/30); la data del formulari es tria **amb el mateix calendari**
—el mes fa de triador i torna al formulari quan el dit tria un dia—, i el formulari es maqueta per a la vista **amb la banda del
teclat al vidre**, que és el que fa que les nou files hi cabin (docs/45). El recordatori és una alarma del sistema amb
`raise` i `persist` que es torna a armar a cada desat, i el que sona obre el dia de l'event (docs/30, docs/60).

**`meteo`** —*Meteo*— (0.189.169) és el temps de la casa: el termòmetre i les barres de la humitat **pintats a mà** —aquest
sistema no té instrument ni control de barres, i un instrument es mira i no es toca—, la temperatura de les últimes hores en un
**`ui.chart`** i les tres finestres del paper (**un dia, set dies i tres mesos**, 0.189.174) com a botons. El sensor el llegeix
**una alarma que es repeteix cada deu minuts** —i **una mostra de cada dues lectures** queda al registre, o sigui una cada mitja
hora: la lectura és barata i la pantalla es mira, la mostra és història i noranta dies tenen una mida— i les mostres es guarden a
`/data/meteo/` en **dues cadenes** —quatre bytes per mostra i un de humitat, amb el
`255` per a «aquesta línia no en tenia»— en lloc d'una taula de milers de números; la finestra triada és una preferència
(`fs.data`) i el cercle del dial és la forma de la vista (`state`). I el `°` del termòmetre demana **una font que el porti**:
`dejavusans-bold-latin1.ttf` és la mateixa família del sistema amb el joc Latin-1 a dins, i la pàgina la demana per a si mateixa
(docs/30, docs/45, docs/75).

**`weather`** —*Weather*— (0.197.1, l'amo: *«Doncs anem a fer una app nova, es de previsió meteorològica, li caldrà una icona.
L'app connect amb OpenWeatherMap»*) és **el cel que ve**, que és el contrari de la `meteo`: aquella llegeix un sensor de la casa i
aquesta demana el pronòstic. Tres pàgines —**Now** amb el número gran, el dibuix de la condició, el que se sent, el mínim i el
màxim d'avui, el vent i d'on bufa, la humitat, la pressió, els núvols, la visibilitat, l'UV i les dues hores del sol; **Days**
amb els deu dies, un per fila, el mínim i el màxim **sobre la mateixa barra** perquè una setmana es llegeixi mirant-la; i
**Hours** amb la vintena d'hores en una corba i la probabilitat de pluja en barres a sota— i les tres surten de **tres crides de
l'One Call API 4.0**: `current`, `timeline/1day` (deu dies en una sola resposta) i `timeline/1h` (vint hores en una altra). El
minut a minut i el quart d'hora són per a un telèfon sempre encès; les alertes només arriben com a identificadors i llegir-ne el
text costa una crida per alerta.

**El pla de la clau mana quin camí es demana** (0.197.4): l'One Call 4.0 és una subscripció a part i una clau que no la té
contesta `401` a les tres crides; la mateixa clau, però, porta anys funcionant amb les **dues crides gratuïtes** —`data/2.5/weather`
amb el moment, la sortida i la posta a `sys` i el mínim i el màxim del dia a `main`, i `data/2.5/forecast` amb **quaranta trossos
de tres hores** (cinc dies) a `list`—, o sigui que l'app **cau al pla gratuït** i ho diu un cop al registre. La pàgina no canvia
de forma: canvien els dies (cinc en lloc de deu), les hores (els primers trenta-sis, en trossos de tres) i el fet que els dies
s'han de comptar, perquè la 2.5 dona trossos de dia i no dies; el que la clau no paga no s'escriu com una línia amb dos guions a
sota (`dew --`), sinó que la línia no hi és, i el nom del lloc surt del `city.name` de la resposta quan el fitxer de la persona no
en diu cap.

La clau i el lloc són de la persona i viuen a **`/data/weather/openweather.txt`** (`appid`, `lat`, `lon` i, si vol, `name`,
`units` i `lang`): el fitxer el crea l'app buit el primer cop, es pot deixar en **dos llocs** —el racó de l'app, que és el que
sobreviu a reinstal·lar-la, o el seu `res/`, que és el que viatja amb ella— i mana el primer que hi sigui. `openweather.txt` és
al **`.gitignore`** i el repositori només porta la mostra de **`data/openweather.sample.txt`**. **`units=metric` és el de sèrie** —i `imperial` o `standard` es trien al
fitxer—, i `lang=ca` dona la descripció en català. **Cap certificat ni cap clau no s'escriuen al codi**: la petició passa pel
client del sistema amb el paquet d'autoritats de l'IDF (docs/50).

L'última resposta **va al disc i val vuit hores** (0.197.2, l'amo: *«l'app ha de guardar el resultat al disc per poder-lo
consultar durant les properes 8h (l'app revisa el ctime del arxiu descarregat, si han passat > 8h el demana de nou)»*): el que
el servei ha contestat es desa a **`/data/weather/forecast.txt`** i la pàgina el llegeix sense demanar res mentre el fitxer
tingui menys de vuit hores, que és el que fa que tres crides costin nou al dia en lloc de cent quaranta-quatre. L'edat que
compta és **la del fitxer** (`fs.stat`), no la que el fitxer diu de si mateix; una pàgina que es queda oberta mira el rellotge
cada cinc minuts i es refresca tota sola quan el termini venç, i la línia de sota el títol diu de quan és el cel que es mira.
**El botó de refrescar només hi és quan l'última petició ha fallat** (l'amo: *«El botó de refresh només si la petició ha
fallat»*). El que el servei diu quan diu que no es llegeix i es tradueix —`Invalid API key (401)`,
`too many calls today (429)`— perquè un número sol no diu a una persona què li passa. I els dibuixos de les condicions són
**formes del sistema** —el sol amb vuit raigs, la lluna amb la mossegada, el núvol de tres dents i el que cau de sota—, no
imatges: trenta-dues icones de l'API són trenta-dues imatges que la placa hauria de desar i escalar (docs/30, docs/45, docs/75).

**I la clau i el lloc s'escriuen a la pàgina** (0.199.4, l'amo: *«Quan l'app falla no deixa accedir a Settings de l'app»*):
l'**engranatge del sistema** a dalt a la dreta obre una pàgina de tres caixes —`appid`, `lat` i `lon`— i un `Save` que desa
**`/data/weather/openweather.txt`, el mateix fitxer que l'app llegeix**. El fitxer continua sent la font de la veritat —una clau
que viatja amb la targeta o una que es copia amb el cable no es perden—, però una placa sense credencials **no necessita un
editor de text**: el que el servei no pot fer, es diu, i el que la persona pot arreglar, s'arregla allà mateix. La pàgina de
sota diu el motiu de la fallada i prou —`E_HTTP`, el número que el servei ha dit—, i la d'ajustos és l'única que en pot dir més.

**La forma de la vista va a `state`** (0.199.4): la pàgina on era la persona, el control que tenia el cercle i **el que hi ha a
les tres caixes** —també el text escrit i encara no desat, perquè la banda del teclat canvia l'alçada de la vista i la pàgina es
torna a fer, i el que s'ha escrit ha de venir de l'app i no del control que se n'ha anat— (docs/30 § «La sessió `state`», i la
norma de `.github/instructions/apps-state-session.instructions.md`).

**Dues tintes i un control de llista** (0.199.6, l'amo: *«1- NO USIS COLOR GRIS CLAR. 2- Si fas una llista, que sigui amb un
control UI de llista»*):

- **La jerarquia la fa la mida i no el to**: `INK` (0) i `PAPER` (15) i prou, com `meteo` i `agenda`. El nivell 8 que hi havia a
  la línia de l'edat, a les dades d'ara i a les llegendes de la pàgina d'ajustos era un gris clar, i en aquest vidre un gris clar
  no és un to més fluix —és una lletra que es llegeix pitjor— (docs/30).
- **El que és una llista és una llista del sistema**: el `Now` en té una (les tretze dades), amb `row_height`, `separator` i el
  peu del paginador que ve amb el control, i `dim` a la tinta perquè el detall del costat no sigui un gris clar. El dit passa la
  pàgina i les fletxes del dial també, i l'app no compta files ni talla la darrera pel píxel (docs/30 § `ui.list`). La llista es
  torna amb la resta de controls a cada `paint` (docs/45).

**Tres pàgines i tot el que el servei diu** (0.199.7, l'amo: *«forecast.json te varis dies d'informació, no em crec que només es
diguin els dies i la temperatura. Usa tota la informació i mostra'n interficie mes complet amb TOTES les dades»*):

- **`Now`, `Days` i `Hours` amb la tira del sistema** i l'engranatge a la dreta, amb les mides del Jellyfin. `Now` és la resposta
  d'ara amb **el nom de cada número** (tretze files: el que sent, la mínima i la màxima, el cel, la humitat, la pressió amb el
  nivell del mar i el del terra, el vent amb la direcció i les ratxes, els núvols, la visibilitat, la pluja i la neu de l'hora i de
  les tres hores, les coordenades, el país i l'hora de la resposta). **El sol no hi és com a fila** (1.9.2): el que era
  `Sun 07:14 / 17:52` s'ha de llegir, i ara es veu.
- **El sol és un dibuix a la capçalera** (1.9.2, l'amo: *«posa la informació de "sun rise" i el "sun set" d'una manera més
  gràfica: al costat on posa la localització en text gran junt a la icona del temps i la temperatura… a la dreta hi ha espai per
  l'icona de sunrise i sunset. Posa l'hora de sunrise sobre l'icona de sunrise i l'hora de sunset sota de l'icona de sunset»*): a
  la dreta del grau gran i abans de l'engranatge, **les dues icones costat a costat** (1.9.3, *«les dues icones costat a costat»*)
  amb **l'hora de sortir el sol a sobre de la primera i la de pondre's a sota de la segona**, o sigui que el que es llegeix és el
  camí del sol: puja per l'esquerra i baixa per la dreta.
  **El dibuix és el glif `sun` de Font Awesome, tallat per l'horitzó, i una fletxa** (1.9.4, l'amo: *«el sol ha de quedar tallat per
  l'horitzó, l'horitzó ser una línia més gruixuda i les fletxes també»*): al `icons.json` de la família 5.15.4 **lliure** no hi ha
  `sunrise` ni `sunset` —són de la versió de pagament— i el que hi ha és `sun` (f185), `moon` i `cloud-sun`, o sigui que es fa el
  que fa la família de pagament: el sol de la casa —el `01d` de `tools/make_weather_icons.py`—, **l'horitzó que el talla** (tot el
  que queda sota la ratlla es torna de paper, a dos terços de l'alçada) i **la fletxa que diu quina de les dues coses és** (amunt el
  que surt, avall el que es pon). La ratlla és **de quatre píxels i amb les puntes rodones** (1.9.5, *«les vores de l'horitzó
  arrodonides»*: les files de dalt i de baix entren dos píxels i les del mig no, que és com s'arrodoneix una punta quan el vidre no
  té traços amb caps) i la fletxa és **un pal de quatre píxels amb un cap triangular ple** (1.9.5, *«i la fletxa fes-la bé. més
  gruixuda»*), que a aquesta mida és el que es llegeix; abans eren tres línies primes i el que es veia era una agulla. La fletxa viu
  **al cel**: comença a dalt i s'acaba damunt de l'horitzó, o sigui que no té cap cama clavada a la terra. La frase del cel que hi
  havia al costat del grau compta l'espai que ocupa el bloc i, si no hi cap, baixa sota el número com sempre (docs/30, docs/45).
- **`Days` suma cada dia de les seves peces** —la mínima i la màxima de les peces, la pluja i la neu sumades, la humitat, la
  pressió, els núvols i la visibilitat mitjanes, la ratxa més forta i el cel que més s'ha dit— i **no inventa res**: una mitjana de
  paraules no vol dir res, i per això el cel del dia és el que més ha sortit.
- **`Days` i `Hours` són gràfiques i no llistes** (0.200.37, l'amo: *«Mostra "Days" amb gráfiques, no com una llista»* i *«La
  pestanya "Hours" es horrible, un simple log, mostra-ho gràficament»*): **tres gràfiques per pàgina** —la temperatura, la humitat i
  la pressió—, la de dalt amb **dues línies, la mínima i la màxima**, i els dies a l'eix horitzontal. A `Hours` el mateix dibuix
  sobre les quaranta peces, amb cada dia marcat per una ratlla i el seu nom a l'eix de sota i l'hora escrita on hi cap. La corba
  la dibuixa l'app (`a_graph`, amb `ui.rect`, `ui.text` i els punts de cada sèrie) i no un control del sistema: el pas dels noms,
  els números que s'escriuen i l'aire de cada cosa es compten amb la lletra de debò, que és el que fa que quaranta punts i cinc
  dies no es trepitgin.
- **Una passada neta només quan canvia la pàgina** (`gc16`): la mateixa pàgina que només canvia de dades va amb `gld16`, i així
  una descàrrega que arriba no costa una passada de tres-cents mil·lisegons.

**Les respostes es demanen cada tres hores** (0.200.46, l'amo: *«canvia a 3h enlloc de 24h»*): `now.json` i `forecast.json`
es tornen a baixar quan **l'hora del fitxer** diu que són més vells de tres hores —o quan no hi són—, i si no, la ràdio no es
toca. **I una resposta d'un altre lloc no compta com a nova** (0.200.52): l'edat diu quan es va preguntar i no què contesta, o
sigui que el que es compara és el `coord` que la resposta porta amb les coordenades que el fitxer de la clau diu ara —dos
mil·lèsims de grau, dos-cents metres, que és el marge de l'arrodoniment del servei—. Canviar el lloc al vidre, a més, **esborra
les dues respostes** quan es desa la clau: eren la resposta a una altra pregunta, i el que hi havia fins avui era el temps de
l'altre lloc al títol fins que venci el termini (l'amo: *«no sembla agafar correctament les dades»*).

**I les coordenades van amb tota la precisió del fitxer** (0.200.52): l'adreça es construïa amb quatre decimals i el fitxer en
guarda set, o sigui que el servei responia per un punt a deu metres del que la persona havia demanat —i el nom del títol és el
que el servei diu d'aquell punt, que amb quaranta metres de diferència pot ser un altre barri—. Sis decimals són onze
centímetres i els mateixos caràcters. Tres hores és el pas del propi `forecast` —una peça cada tres hores i cap de nova dins d'una peça, o sigui que demanar-lo
més sovint és demanar el mateix— i vuit peces d'un dia: un fitxer de fa un dia ja n'ha perdut vuit de les quaranta. El que mana
segueix essent el `mtime` i no un comptador, i **una placa sense rellotge baixa sempre** (docs/30, docs/70).

**I el que el cel deia abans no es llença** (0.200.53, l'amo: *«ha de guardar els arxius anteriors abans de descarregar els nous
per fer historial»*): abans de demanar una parella nova, `now.json` i `forecast.json` **es mouen sencers** a
`/data/weather/history/` amb el moment que la resposta porta al nom —`now-20261203-2035.json`, el `dt` de la resposta i no l'hora
del disc—, o sigui que l'ordre alfabètic dels noms és l'ordre del temps. El prestatge té **vuit llocs de cada mena** —un dia
sencer de respostes de tres hores— i el que marxa és el més vell. **Un moviment i no una còpia** (`fs.rename`): setze kilobytes
del pronòstic copiats per dins d'una cadena de Lua serien setze kilobytes del pressupost de l'app per a una feina que el disc sap
fer sol. **I si la descàrrega falla, la parella torna al seu lloc**: el vell es fa a un costat per fer-hi cap, i una pregunta que
no obté resposta no pot costar la que ja hi era. Canviar el lloc al vidre segueix esborrant les dues respostes —són la resposta a
una altra pregunta— però **no toca l'historial**: el que hi ha al prestatge és el que el cel va dir en aquell moment, amb les
seves coordenades a dins (docs/30, docs/70).

**Els codis del cel i les divuit icones** (0.199.8, l'amo: *«Guarda la llista de codis... vaig a buscar-te icones»* i *«baixa
totes les icones … i les deixes a res/»*):

- **`apps/weather/conditions.lua`** porta la taula que el servei publica
  ([weather-conditions](https://openweathermap.org/api/weather-conditions#Weather-Condition-Codes-2)): quaranta-set codis amb el
  grup, les paraules del servei i la icona, els divuit dibuixos amb el seu nom, i `of()`, `icon_of()` i `file()`. Un codi que la
  taula no porta es respon pel seu grup (`8xx` és núvol) i un que no és número és `nil`.
- **Les divuit icones són a `res/` de l'app** —`01d.png` … `50n.png`, cent per cent i amb alfa, de `openweathermap.org`— perquè
  una app porta el seu `res/` amb ella; **les de `@2x` no existeixen** (el servidor respon `404`) i s'han demanat les normals.
  `file()` dóna el camí, i la pàgina el construeix igual amb el camp `icon` de la resposta (0.199.9).
- **I el cel s'hi dibuixa** (0.199.9, l'amo: *«doncs integra-les»*): la icona de la resposta es pinta **al costat del grau gran del
  `Now`** —`ui.image` amb `mask`, que deixa el paper a les cantonades transparents— **damunt d'una placa de tinta** (0.200.37): el
  dibuix del servei és un núvol blanc amb una ombra grisa i sobre el paper no s'hi veia, o sigui que el que quedava era l'ombra i
  semblava una zona que no es refrescava. `Days` i `Hours` no en porten: allà el que es llegeixen són les corbes.
- I el fitxer de la clau, `res/openweather.txt`, segueix sent el que el repositori no guarda: el seu `res/.gitignore` el té, i
  `tools/make_disk.py` el copia a `data/weather/` quan munta la imatge (docs/70).

**`brokenapp`** —*Broken App Test*— (0.189.162) és una app que existeix per **trencar-se**: set botons, set maneres de petar (un
`nil` indexat, un global que no és funció, un `error` amb missatge, un `error` amb taula, dues taules comparades, una recursió sense
fi i una cadena que no cap a la memòria). És la manera de veure la pàgina d'error del sistema sense haver d'espatllar una app de
debò, i cada botó deixa el seu nom al registre abans de petar (docs/30).

**I el setè botó era una ment** (0.190.2, l'amo: *«Perqué l'app de test no peta?»*): era «un bucle sense fi», i en aquest sistema un
bucle sense fi **no és una manera de petar** —el pressupost del torn és un tall i no una mort (docs/20: una app que no cedeix el
torn segueix corrent i el sistema recupera el seu entre dues porcions)—, o sigui que el botó deixava l'app viva i penjada i la
pàgina de l'error no arribava mai. Ara compara dues taules, que sí que és un error, i **un cas de la suite polsa els set botons**
(`test_every_button_of_the_broken_app_ends_with_the_page_of_the_error`) perquè una app d'exemple que deixa de petar no torni a
passar desapercebuda (docs/30, docs/80).

Les altres apps —`about`, **`agenda` (0.189.171)**, **`appinfo` (0.189.157)**, `battery`, `calculator`, `clock`, `device_lock`, `editor`, `fonts`,
**`gradient` (0.190.86)**, `home_eink`, `life`, **`meteo` (0.189.169)**, **`minesweeper` (0.190.76)**, **`moonlight`
(0.200.0, [docs/41](41-moonlight-installer.md))**, `reader`, `settings`, `shell`, `splash`, `timeclock`, `tz`,
**`weather` (0.197.1)**, `wipe`, `2048` i
`rainbow` i **`stats`**, amb **`brokenapp`**— segueixen la
mateixa convenció,
amb el seu `res/icon-source.png` i el seu `res/icon.png`, i des de la 0.153.0
**totes les apps del disc declaren `icon`**: el camp va néixer perquè el manifest el pogués dir el dia que la
pàgina de les apps es dibuixés, i aquell dia és el llançador, que les posa a la seva graella (docs/30, docs/85).

**Les apps de prova porten el lunokhod** (0.169.4, l'amo: *«una icona del lunokhod estaria molt guay»*): una
app que existeix per mesurar o per provar el sistema —avui `luaperf` i **`gradient`**, que és el full de proves dels setze
nivells del vidre (0.190.86)— no dibuixa una icona pròpia, sinó que
comparteix un sol dibuix, el del rover que dona nom al sistema. El mestre és **fora de l'app**, a
`tools/icons/Lunokhod.png` (448×448, 2 888 B), perquè és el mateix per a totes, i el que el manifest nomenja
surt d'ell amb la recepta de sempre:

```
python3 tools/make_icon.py --png tools/icons/Lunokhod.png --out apps/luaperf/res/icon.png
```

El `res/icon.png` sí que és de l'app —el manifest no pot nomenar res de fora de la seva carpeta, i el nucli
buida el camp si ho intenta—, però el dibuix no s'hi copia: una còpia per app seria un lunokhod vell el dia
que el dibuix canviï.

**I el lunokhod és de les apps de prova, no de les que una persona fa servir** (9/11, l'amo): una app que existeix
per mesurar o per provar el sistema el porta perquè es vegi d'un cop d'ull quina mena d'app és; una app de debò
—l'editor, el lector, la calculadora, la de la zona horària (`tz`), l'esborrador (`wipe`, que dibuixa una paperera amb
les seves tres costelles) i la de les cares (`fonts`, un full amb una `Aa` sobre un regla)— dibuixa la seva,
amb el seu `res/icon-source.png` i la recepta de dalt —la `battery` també, i la seva icona surt de l'`icon.icn` de
l'original, convertit amb `tools/make_icon.py` (docs/45)—. El que no pot passar és que una app de prova
s'amagui darrere una icona que sembla d'una app normal.

### La norma: **totes les apps porten icona** (0.170.1)

L'amo: *«fes una norma, totes les apps han de tenir icona»*. Una app d'aquest projecte **declara `icon` i el fitxer hi
és**: el manifest el nomena, el dibuix és a `res/` i és un **PNG** amb alguna cosa a dins. No és un consell i no és
decoració: el llançador dibuixa la imatge de cada cel·la, i una app sense icona és una cel·la amb la primera lletra
del nom en una caixa —el llançador ho diu, `home: <id> has no picture`—, o sigui una app que sembla inacabada al
costat de les altres.

- **Qui ho comprova**: la prova `test_every_app_of_the_repository_carries_an_icon` (`test/test_apps`), que passeja
  `apps/` amb el disc del PC i, per a cada `manifest.json`, exigeix el camp, que el camí quedi dins de la carpeta de
  l'app i que el fitxer existeixi amb la signatura d'un PNG i més de dos-cents bytes. Una app nova sense icona posa la
  suite en vermell el mateix dia que es crea, que és quan és barat arreglar-ho.
- **La icona és una imatge i no un dibuix a mà**: `tools/make_icon.py` baixa el mestre (`res/icon-source.png`, o el
  lunokhod compartit de les apps de prova) a un PNG de 94 × 94, que és la mida que el llançador li dona.
- **El nucli no refusa un manifest sense `icon`**: el camp és opcional per al sistema —una app de fora pot no dur-ne i
  la seva cel·la ensenya la lletra— i la norma és del projecte. El dia que una app de fora vulgui entrar aquí, el que
  li falta és el dibuix, no el permís (docs/30, docs/85).
- **I qui toca una app mira la icona** (9/11, l'amo: *«si generes alguna app o la modifiques, revisa si l'icona no hi és
  per posar-ne una (amb l'estil de les altres)»*): crear una app, portar-ne una o canviar-ne la pàgina vol dir mirar si
  el manifest en declara una i si el PNG hi és; si no hi és, s'hi posa **amb l'estil de les altres** —el dibuix a
  `res/icon-source.png`, 448 × 448, els quatre grisos del projecte del paper, i la recepta de `tools/make_icon.py`— i no
  una forma nova. És el que fa que la graella del llançador sembli una graella i no una llista de deures.

## Les càmeres de la casa: `cameras` (1.1.7)

L'amo: *«ara fes una app per el T5S3 Pro que obri el wifi, escolti mdns per obtenir les càmeres i permeti veure captures
d'elles»*. És `apps/cameras`, i és **la primera app que fa servir la càmera d'una altra placa**: el contracte sencer és a
docs/47 i aquí no s'inventa res.

- **La llista surt de l'mDNS**: `mdns.find('_lunokcam', '_tcp', 2000)` i una fila per càmera amb el seu nom i el que la càmera
  diu de si mateixa (la mida de la foto i la petjada del certificat, curta). Una càmera que no arriba es pot **donar a mà**:
  `run cameras 192.168.1.41` (i `http://` al davant per a una que no xifra).
- **La clau la dona la persona una vegada i prou** (1.2.0, l'amo: *«guarda el nom mdns i la key, així la propera que veiem la
  càmera no cal key»*): la càmera la treu pel consola quan arrenca, la caixa de text la rep, i el que es desa és
  `/data/cameras/<nom>.key`. No hi ha cap clau per defecte i no se'n genera cap.
- **La llibreta desa on és la càmera i no com es diu** (0.3.4): a `/data/cameras/known.txt`, la columna de l'adreça hi era el
  **nom** de l'mDNS, i un nom només es resol mentre l'mDNS contesta — i el dia que la llibreta serveix és justament el dia que no
  contesta. El resultat era `E_HTTP: could not open the page` amb la URL `https://lunokos-5346:443/…` i la càmera perfectament viva
  a la xarxa. Ara s'hi escriu **l'adreça que ha vingut amb la resposta** (`address` de l'mDNS) quan n'hi ha, i una llibreta vella
  amb el nom a seques es pregunta com a **`<nom>.local`**, que és el que el resoledor sap buscar.
- **I la càmera queda apuntada a una llibreta**, `/data/cameras/known.txt`, amb `nom`, `adreça`, `port` i si xifra. Serveix per a
  dues coses: **la càmera surt a la llista encara que l'mDNS no contesti** en aquell moment, i **el nom i l'adreça són la mateixa
  càmera** — qui ha escrit la clau per a `192.168.1.41` no la torna a escriure quan la mateixa càmera es presenta com a
  `lunokos-5346`, perquè la clau es busca pel nom **i per l'adreça**. El nom de la llibreta no es reescriu: si la càmera es va
  conèixer per mDNS, aquest és el seu nom i l'adreça només és on és avui.
- **La connexió va xifrada i el certificat no es valida, i és una decisió** (1.2.5): la càmera es fabrica el seu certificat al
  primer arrencada i cap autoritat l'avala, o sigui que **cap client no en pot comprovar l'origen**. Es fa `http.download` amb
  **`insecure = true`** —la clau i la foto no viatgen en clar— i el que no es pot afirmar és que el servidor sigui qui diu ser.
  Fixar-lo demanaria tenir el PEM abans de parlar-hi, i les dues maneres de tenir-lo (una porta en clar a la càmera, o acceptar-lo
  a cegues) són pitjors que el xifrat sol. La petjada que la càmera anuncia per mDNS es continua **mostrant** a la fila, perquè una
  persona la pugui comparar amb la del consola de la càmera (docs/30, docs/47). **I `insecure` és de la petició, no del sistema**
  (1.2.6): viatja dins la feina i mor amb ella, o sigui que la foto de la càmera és l'única cosa que es baixa sense comprovar el
  certificat i la pàgina següent torna a exigir-ne un de debò.
- **La clau es llegeix del quadre en el moment de prémer**, no de la còpia que deixa `on_change`: un quadre no avisa a cada tecla, i
  amb la còpia buida i quaranta-tres caràcters escrits a dins, la clau no s'ha desat mai. Quan es desa, el consola ho diu amb el
  camí (`cameras: the key is kept at /data/cameras/lunokos-5346.key`).
- **Tocar una fila obre la pàgina de la càmera, i no la foto** (1.2.4): amb la clau desada, la fila anava directa a la foto i la
  pàgina de la càmera no s'arribava a veure mai — o sigui que **`Forget the key` era inabastable**. Un toc més i tot és on es veu:
  el nom, si la clau hi és (i quantes lletres té, mai el text), `Take a picture`, **`Forget the key`** (esborra el fitxer del nom
  **i el de l'adreça**, que si no la clau tornaria per l'altre nom; el certificat i la foto es queden) i `Back to the cameras`.
  Amb el teclat a dalt els botons són més prims, que si no tres no hi caben. Quan no hi ha clau, la pàgina demana el text amb un
  quadre i la llegenda diu **`The key of this camera`** i prou (0.3.1): la frase sencera —«(it is on its console)»— es tallava a
  mig mot, i mitja frase no diu res (docs/30).
- **Res de caràcters que la font no tingui** (1.2.3): els punts grossos `•` i el punt volat `…` no són a la cara del sistema i a la
  pàgina sortien com a gargots — «la clau surt mangled». El que es diu és `the key is kept (43 characters)`, i els missatges són
  ASCII. **I quan el certificat no arriba, el missatge porta l'adreça que s'ha provat**: provar l'A de l'mDNS i el nom del SRV són
  dues coses i ara es fan les dues (vuit segons cadascuna), perquè a la placa hi ha hagut moments en què una hi era i l'altra no.
- **I la pàgina cap amb el teclat a dalt**: la banda del teclat pren la meitat del vidre, i una pàgina feta per al vidre sencer
  deixava el botó de fer la foto **a sota la banda** — només es podia prémer Tornar. Quan l'altura és curta la pàgina deixa el títol
  i la línia del que ha passat i es queda amb el quadre i els dos botons, i la banda es demana amb el seu `target` i es torna a fer
  la pàgina a cada canvi de mida (`on_resize`), com fa el wifi (docs/30, docs/90).
- **La foto no passa per Lua**: `http.download` la deixa a `/data/cameras/<nom>.jpg` i el que la pinta és `ui.image`, com al
  visor d'imatges. La pàgina de la foto és **pintada a la vista i no un canvas** —el canvas de la mida del vidre seria un altre
  bloc de píxels per a una imatge que ja en té els seus—, i el toc demana una altra foto mentre el títol torna a la llista.
- **La URL que es demana és la de la càmera i res més** (0.3.2): `https://<adreça>:<port><path>?key=<clau>`. La mida **no es
  demana**: `size=` fa que el servidor tanqui el sensor i el torni a obrir, o sigui que el client li canviava la mida a cada foto i
  la càmera podia quedar-se sense sensor a mig camí (`500 E_CAMERA`) — i a l'emulador això no es veia perquè la càmera falsa
  s'empassa la query sense llegir-la. La mida és de la càmera i el client ensenya la que ella anuncia al TXT (`shot=svga`).
- **La sessió `state` és només quin nom era obert** (`v1`): la llista és de la xarxa i l'ordre no és de ningú (docs/30, docs/45
  § 5 bis). La foto que torna després d'un son és la que hi ha al disc, si encara hi és.
- **Permisos**: `admin` (obre la clau del wifi del panell, com fa la càmera, que ha de poder arribar a la xarxa tota sola),
  `app`, `button`, `cfg`, `console`, `fs`, `http`, `mdns`, `net`, `sys`, `touch` i `ui`. Els maquinàris són `display`,
  `net_mdns` i `net_wifi`.

## Instal·lació

| Via | Estat |
|---|---|
| `pio run -e m5-atom-lite-idf -t uploadfs` (imatge de `data/`) | És la via de la v1 |
| Copiar el directori a `/sd/apps/` | Sí: el Paper munta la targeta a `/sd` (docs/50) i `apps` i `run` la busquen abans que la flash (0.86.0) |
| Baixar-la per Wi-Fi des del prompt | Fora de la v1 |

Desinstal·lar és esborrar el directori. Les alarmes persistents d'una app que ja no hi és es
descarten a l'arrencada, amb una línia al log.
