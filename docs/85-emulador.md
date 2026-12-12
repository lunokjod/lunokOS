# 85 · Emulador

### La càmera i el servei web del model (1.1.0, docs/47)

El model de la TimerCamera-F porta **una càmera de debò en el que importa**: `esp_camera` no hi és, però `--no-camera` no es passa i
`/take_picture/` torna **un JPEG de veritat** —64 × 48, un degradat de 240 bytes generat amb ImageMagick per a aquest
projecte—, o sigui que el camí sencer (la clau, la ruta, la capçalera, els bytes) es pot provar al PC.

`--web-port <n>` (8080 per defecte, `0` = enlloc) fa que el servidor de l'app escolti **en un socket de debò** a `127.0.0.1`, amb
una tasca del host que accepta, crida el porter del nucli i contesta. **El que no modela és el TLS**: el model diu
`web.caps().tls` fals i una petjada buida, i el xifrat es valida a la placa (docs/47).

El mDNS és un **registre i no un protocol** (el 5353 del host és de l'avahi): apunta el que s'anunciaria, refusa el que la placa
refusa —una clau en un TXT— i `mdns.find` contesta el que ja s'ha anunciat en aquest mateix procés.

## Per què hi és

Perquè el cicle de treball no sigui «editar, compilar, flashejar, mirar el port, tornar-hi». Amb
l'emulador el cicle és «editar, `run <id>`, mirar la consola». I perquè les proves de debò —les que
executen una app sencera— es puguin fer en un portàtil sense tenir la placa endollada.

**L'emulador no és una maqueta: és el mateix codi.** Mateix nucli, mateix intèrpret, mateix VFS,
mateixes promeses, mateixos pressupostos. Només canvien les dues capes de sota.

## Com s'engega

Hi ha dues maneres i **només una és interactiva**:

| Via | Què passa |
|---|---|
| El binari directament, en un terminal | És la bona: stdin i stdout són el terminal i el prompt respon |
| `pio run -e emulator -t exec` o `-t upload` | No poden passar `--board`, i el binari es refusa abans de fer res (`which board is this emulator?`). Encara que se'ls donés, PlatformIO executa el programa amb la sortida conductada: el prompt es queda al buffer i **el que escrius no arriba enlloc** |

Al repositori hi ha la tasca de VS Code **lunokOS: emulator**, que compila i executa el binari amb el terminal connectat de debò. També es pot fer a mà:

```
pio run -e emulator
.pio/build/emulator/program --board m5stack-paper
```

**La placa és obligatòria i diu el maquinari**: `--board m5stack-paper` dona l'emulador amb vidre, GT911,
targeta, FRAM, rellotge amb pila i bateria; sense l'opció el binari es refusa i en llista les quatre.

**I `--board ttgo-t-koala` és la LilyGO T-Koala** (0.94.0): el model del WROVER-B amb **4 MB de PSRAM
mapejada** (8 MB al xip), una targeta al seu directori i un llum. No té vidre ni tàctil i el
emulador tampoc no els hi dona; la bateria no s'anuncia perquè el divisor del carregador no està documentat
ni mesurat (docs/50, docs/95). És el mateix model que el firmware respon com a `sys.board`, o sigui que
una app pot portar `"boards": ["ttgo-t-koala"]` i provar-se aquí abans de flashejar.

**El prompt s'edita** (2/11, 0.46.0): esquerra i dreta mouen el cursor per la línia, amunt i avall
recorren les **vuit ordres** més recents (i baixar més enllà de la més nova torna el que s'estava
escrivint), i Inici/Fi/Supr també hi són. **La línia es redibuixa amb espais i retrocessos i prou**
(0.190.92, i des de la 0.190.187 no queda cap codi d'escapament al sistema): el mateix dibuix que entén
qualsevol port, el cable i el vidre inclosos (docs/30, docs/75). Al prompt `lua>`, **Ctrl+D** tanca la sessió
de l'intèrpret igual que `exit`; la línia que s'estigués escrivint es descarta.

**I al prompt del shell, `exit`, `logout` i Ctrl+D tanquen la sessió** (8/11, 0.158.0, demanat per l'amo), i
**què vol dir tancar ho diu la consola i no el shell** —`IConsole::virtual_terminal`, que l'emulador encén des de
`main_host` amb `pal::set_virtual_terminal(true)`—:

- **En un port sèrie**, que és la consola d'una placa, **la sessió no es tanca de veritat**: no hi ha ningú a
  l'altre costat que pengi el fil i és l'única porta d'un sistema sense vidre. El sistema diu `logout: the
  session is closed; press Enter to open a new one`, la línia que s'estigués escrivint es descarta, **el que
  arriba no és cap línia** —ni una lletra, ni una fletxa— i **l'Enter obre una sessió nova** (`login: a new
  session`) i la consola torna a començar. És el que fa un *getty*.
- **En un terminal virtual**, que és la consola de l'emulador —un programa d'un PC que algú ha arrencat i pot
  penjar—, **la sessió es tanca de debò**: la línia es diu, el port s'escorre (`flush`) i **l'execució
  s'atura**, que a l'emulador és el mateix que fa `poweroff`.

**Ctrl+D al prompt del shell** és el mateix que `exit`; al de `lua` segueix volent dir «surt de l'intèrpret».

**`help` amb una comanda és l'ajuda d'aquella comanda** (0.88.1): `help repo` són les tres línies de `repo` i cap
altra, `help repo install` és la d'aquella sintaxi, i un mot que només és el començament d'una comanda no ho és
—`help pow` respon `no such command: pow` i diu on és la llista sencera— (docs/30).

**I no hi ha paleta** (0.190.92, l'amo: *«esborra la comanda "ansi" i treu els textos ANSI del codi»*): el
prompt, els errors, `ls`, `help` i `log` escriuen text pla, i el nivell d'una línia del registre es llegeix a
`[W]` i a `[E]` i no en un color. `clear` neteja fent pujar el paper, que és el que entén tothom (docs/30, docs/50).

**La pàgina de l'emulador és la de debò** (3/11, 0.61.0): `http <url>` al prompt i `http.get` d'una app
baixen l'adreça de veritat. L'emulador la dona a `curl` en un procés seu —`-q`, sense `~/.curlrc`, fins a
deu redireccions, amb el certificat comprovat contra les autoritats d'**aquesta** màquina— i el cos i el
codi tornen del servidor, o sigui que la comanda ensenya el començament de la pàgina que algú ha
demanat i no una línia que digui l'adreça. El camí no canvia gens: la cua, la promesa, el termini de
40 s, els 16 384 B i els codis `E_*` són els del nucli, i el que el servidor trigui es paga de debò. Una
adreça que el client de la placa no parla (`ftp://`, un camí d'aquest disc) és `E_HTTP` i no una tasca
refusada. **Una pàgina que no cap en memòria va sencera a un fitxer**: `http <url>` la desa a la
targeta o a la flash quan passa dels 16 384 B i en diu el camí, `http <url> <path>` l'hi desa sempre, i
una app fa el mateix amb `http.download` dins del que pot escriure (docs/30, docs/70). Un
`curl` que no és en aquesta màquina dona `E_HTTP` i ho diu una vegada a la consola. **I diu qui és** (1.0.10): el mateix
`User-Agent` de tot el sistema que porta la placa (`-A lunokOS (ESP32; +https://github.com/lunokjod/lunokOS)`, docs/30 § `http`), perquè
un servei que demana el nom del client el vegi aquí com el veurà a la placa. **`--http-fake`**
torna la pàgina de mentida, i les altres quatre opcions `--http-*` la demanen totes soles: és el que
vol una prova que no ha de dependre de la xarxa. I cada run ho diu una vegada a la consola d'errors —una línia
que comença per `emulator:` i diu que `http` baixa la pàgina de debò—, perquè una petició que surt
d'aquesta màquina no ha de ser una sorpresa.

**Un emulador que només sap contestar una pàgina no pot provar una cadena** (4/11, 0.88.6): `repo install <app>`
demana el llistat de l'app, el llistat de cada carpeta i cada fitxer, i tots són respostes diferents del mateix
servidor. Per això la xarxa falsa té, a més de la pàgina dels `--http-*`, **una taula de respostes per adreça**:
`emu::http_canned(<tros d'adreça>, <cos>, <codi>)` n'hi afegeix una —la primera que encaixa amb l'adreça
demanada és la que contesta, i si no n'hi ha cap, contesta la pàgina de sempre— i `emu::http_canned_clear()`
deixa la xarxa sense cap, que és com comença una prova la seva pròpia cadena. La taula és de l'emulador i no del
nucli: el nucli no en sap res, i la baixada que arriba és la de debò, amb el fitxer escrivint-se pel camí dels
volums. **Un cos que no cap a la taula es refusa** i no es talla, perquè mig llistat és un install que falla
per un motiu que no és el de la prova. Amb això, la cadena d'un `repo install` es prova sencera a l'emulador
(`test_the_repo_command_installs_an_app_with_its_folders` i
`test_an_install_that_hits_a_404_says_so_and_can_be_tried_again`).

Aquestes són les opcions del binari:

| Opció | Què fa |
|---|---|
| `--flash <dir>` | El directori que **és** el volum de la flash (per defecte el que el build va rebre de `platformio.ini`, `build/disk/emulator`, que és `data/` i prou: **la flash de l'emulador no porta apps**, 0.88.2 —les apps hi arriben per la targeta, 0.174.9—); `/littlefs/res` és `data/res` i no es copia res |
| `--state <dir>` | On viuen les memòries que no són un volum: `nvs/` i, quan n'hi hagi, la RTC, la FRAM i l'hora que el xip recorda (per defecte `emulator/`) |
| `--persist` | **La placa no s'ha desendollat**: el run arrenca on el run anterior va deixar la placa, o sigui que la **RTC RAM** no s'esborra ni a l'ATOM (un reinici no apaga el domini del RTC) i **l'hora** de `clock.bin` es llegeix també als models sense pila, amb `source` = `"soc"`. La NVS i la FRAM no depenen d'això: són flash i ferrita i es guarden sempre (docs/60, docs/85) |
| `--fs <dir>` | **Recanvi** del disc quan no hi ha `--flash`: `Options` hi cau si `flash_dir` és nul (`emu_storage.cpp`). El binari sempre acaba de posar `--flash` a `data`, o sigui que **des del binari no fa res**; el fan servir les proves, que es muntin les seves opcions |
| `--sd <dir>` | **La targeta**: aquest directori n'és el volum i es munta a `/sd`. Per defecte `emulator/sd`, **que l'emulador crea sol si el model té ranura** (`make_slot`, i el mateix amb el directori que li diguin). **El que porta el decideix el directori, i el build no hi posa res** (11/11: el directori per defecte arrenca buit i les apps d'aquest emulador són les del disc de la flash), i qualsevol directori és el que hi hagi —una targeta buida és una ranura amb `apps` dient `no apps`, i un directori esborrat és una ranura buida (0.88.2, docs/70, docs/85) |
| `--battery-mv <mv>` | **Una bateria de mentida**: el que llegeix `power.battery()`. **Mana sobre la de la màquina** (la del punt de sota), i el `%` no es posa: surt de la corba de `hal/battery.h`, la mateixa que fa servir el Paper. Un model **sense indicador** (els ATOM) dona `nil` encara que se li digui un número, que és el que faria la placa (docs/30) |
| `--battery-ma <mA>` | **El corrent de la cel·la** (0.190.156, `power.battery().ma` i la potència de l'app Energy): negatiu mentre alimenta la placa, que és el signe que el comptador de coulombs de la T5 S3 Pro dona. Zero —el de sèrie— és una placa que no fa res, i el corrent que el carregador diu que hi entra surt d'aquest mateix número quan és positiu (docs/50, docs/85) |
| `--battery-temp-c <C>` | **La temperatura que el sensor de la cel·la diria** (0.190.156, `power.battery().temp_c10` en dècimes): un model amb indicador i sense aquesta opció **no en diu cap**, perquè un número inventat al costat d'una mesura és pitjor que una absència (docs/50, docs/85) |
| `--charging` | **La placa endollada** (0.189.56): el model de la bateria deia `charging = false` sempre —la Paper de debò no sap distingir el cable—, o sigui que el llamp de la figura de la bateria i la marca del port de la barra no tenien cap cas que es pogués mirar. Amb aquesta bandera el `battery()` de l'emulador diu que sí i no toca res més: la cel·la continua sent la de `--battery-mv` (docs/50, docs/85) |
| `--flush <how>` | **Com arriben els píxels al vidre** (0.189.66): `rows` (el camí de la placa d'avui, 100 µs per fila), `burst` (el cable, una transacció per tros de 2 000 bytes) o `1bit` (un quart dels bytes). El vidre de l'emulador no té controlador i pinta el mateix amb els tres, però **cobra el que cobra la placa** —el model és el de sempre, amb la fila a 100 µs —comptada pel driver el 15/11, docs/95 E-11— i el cable a 800 ns per byte—, o sigui que un run amb `--flush burst` ensenya què s'estalviaria abans que el driver del Paper estigui mesurat. Es canvia en calent amb `panel flush` (docs/50, docs/85) |
| `--signs` | **La franja d'una demostració** (0.189.57): les cinc icones de la barra enceses alhora —el ventall del wifi, la marca del port, la runa del Bluetooth, el rellotge de sorra i la campana de l'alarma—. Les del senyal no es poden encendre totes de debò en un sol run: la provisió vol el Bluetooth, l'NTP vol la xarxa, el cable és `--charging` i el temporitzador és una cua d'alarmes. Serveix per mirar-se la barra sencera d'un cop, que és el que es vol fer quan s'hi toca; a la placa no hi ha res que encengui una icona que no digui la veritat (docs/50, docs/85) |
| `--battery-host` | **La bateria d'aquesta màquina, prestada a la placa, i la demana poques vegades perquè ja ve sola**: en un Linux, un model amb indicador llegeix el `%` de `/sys/class/power_supply` a l'arrencada sense cap bandera (en un altre amfitrió no hi ha res a llegir i la cel·la comença al nominal) i el passa per la **corba de la cel·la del model** (1150 mAh, 4,2 V plena), o sigui que 99 % d'aquest portàtil són **4 190 mV del Paper** i no 12 V d'una bateria de tres cel·les. Si la màquina no en té cap, la cel·la comença al **seu càrrec nominal (3 700 mV, 42 %)** i l'emulador ho diu, perquè una placa amb indicador sempre llegeix alguna cosa. La bandera serveix per **demanar-ho en veu alta** (i perquè se't digui que un ATOM no té indicador); amb `--battery-mv` alhora, l'emulador el refusa (docs/50, docs/85) |
| `--board <nom>` | **Quina placa és l'emulador, i és obligatori**: `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, **`lilygo-t5s3-epaper-pro`** o **`m5-timer-camera-f`** (1.0.20, amb el llum, la cel·la, el pany del corrent, la BM8563 i **una càmera de mentida** des de la 1.1.0 —la de debò i el seu servei HTTPS es proven aquí sense sensor, docs/47, docs/50). `sys.board` respon aquest nom, `sys.emulator` continua cert, i `boards` del manifest es compara amb aquest i no amb el model (docs/50). **El maquinari és el del model**: un ATOM té un llum i una tecla, la Matrix el panell de 25 i el sensor, el Paper les tres tecles, l'indicador de bateria, la targeta i el rellotge amb pila, i la **T5S3** el vidre de 960×540 amb el GT911, el BQ27220, el BQ25896, el PCF8563 i el son profund de tres portes — el mateix que diu la fitxa de docs/50, ni més ni menys |
| `--mem-cap <KB>` | **Baixa** el sostre de la VM (mai per sobre del que té el model, que es refusa: 320 KB als ATOM i 4 096 KB al Paper, docs/75): posa-hi el del model per veure-hi el pic. És el pressupost **de l'app**, i per sota hi ha el de la placa: des de la 0.58.0 el PAL compta la RAM interna i la PSRAM del model i refusa el bloc que no hi cap encara que el sostre de l'app el deixés passar (docs/75, docs/85) |
| `--baud <n>` | La velocitat del port sèrie, en baud: **115 200** per defecte, la de l'UART de la placa, o sigui **86,8 µs per byte** (10 bits a 8N1). `0` treu l'espera, que és el que vol una prova, perquè el seu console és un fitxer i no un cable |
| `--wake-early <ms>` | Que l'emulador torni d'un son **aquesta estona abans** de l'hora que se li ha donat: `0` (per defecte) és el rellotge honrat, i qualsevol altra cosa és un son que s'ha tallat —un dit al botó, un cable, una alimentació que parpelleja— per poder provar el cas en què la placa no arriba a la seva hora (docs/60) |
| `--now <època>` | Fixa l'hora d'arrencada, i **mana sobre el que la placa recorda**. **Es llegeix on es llegeix l'hora i no només en arrencar** (0.152.5): la placa té un rellotge i l'emulador també —un sol objecte per procés—, i la suite en fa molts d'«arrencaments» dins del mateix procés, o sigui que una prova que demanava les nou del matí es trobava un rellotge construït al primer arrencament amb les opcions per defecte i la placa «mai sincronitzada» (`source` = `"none"`, època 0). Sense aquesta opció l'hora surt de `clock.bin` quan la placa té pila darrere el rellotge (el Paper, `source` = `"rtc"`) o quan el run diu `--persist` (`source` = `"soc"`); si no hi ha res a recordar, el rellotge val 0 i `time.caps().source` és `"none"`, com una placa que mai s'ha sincronitzat, fins que algú la posi (`ntp` o una app) |
| `--time-scale <N>` | Accelera el temps N vegades (1000 = un dia en 86 segons) |
| `--seed <n>` | **La llavor de tots els números de l'execució** (0.174.8): la de l'intèrpret —la que dona `math.random`— i la de `pal::system().random()`, o sigui que el mateix número dona la mateixa execució dues vegades; sense el commutador la llavor és el rellotge d'aquesta màquina i el seu procés, i dues execucions no s'assemblen. A la placa no hi ha aquest commutador i no hi pot haver: el número del xip és el seu soroll, i fer-lo previsible seria una avaria, no una comoditat (docs/20, docs/50) |
| `--wifi <ms>` | Quant triga la **xarxa de mentida** a pujar (per defecte 300 ms simulats) |
| `--no-wifi` | Una placa sense ràdio: `net()` és `nullptr` i `net.caps().wifi` és fals |
| `--wifi-fail` | Una xarxa que refusa: la promesa de `net.connect` falla amb `E_NONET` |
| `--wifi-only <ssid>` | **L'única xarxa que aquesta ràdio falsa coneix** (0.200.47): qualsevol altre nom és un punt d'accés que no hi és (`NO_AP_FOUND`, el número 201) i el que es diu sí que s'aixeca. És el que fa possible provar la volta per la llista de xarxes, que amb una ràdio que sempre diu sí no s'arriba a veure mai |
| `--wifi-scan <n>` | Quantes xarxes veu la ràdio de mentida (per defecte 1). Amb `0` és una placa enmig del camp: `net.scan` contesta `0`, no `true` |
| `--prov-ms <ms>` | Quant està obert l'**AP de provisioning de mentida** (per defecte 2 000 ms) |
| `--prov-ssid <s>` / `--prov-pass <s>` | La xarxa que el provisioning fals «rebuifa» (`casa` / `secret`) |
| `--prov-never` | Una placa que ningú no arriba a provisionar: el termini del nucli salta |
| `--prov-fail` | Un provisioning que falla: `E_NONET` i l'AP es tanca |
| `--http-fake` | **La pàgina de mentida**: la descarrega no surt d'aquesta màquina i el cos i el codi són els que diuen les tres opcions de sota. És el que vol una prova que no ha de dependre de la xarxa (docs/85) |
| `--http-ms <ms>` | Quant triga la **pàgina de mentida** a arribar (50 ms; demana `--http-fake` tot sol) |
| `--http-status <n>` | El codi que contesta la pàgina de mentida (200; demana `--http-fake` tot sol) |
| `--http-body <s>` | El cos que contesta la pàgina de mentida. Sense aquesta opció contesta `page for <url>`, amb l'adreça a dins perquè es vegi que el que s'ha demanat és el que torna (demana `--http-fake` tot sol) |
| `--http-fail` | Un servidor que no contesta: `E_HTTP` (demana `--http-fake` tot sol) |
| `--imu-ax <g>` / `--imu-ay <g>` / `--imu-az <g>` | Què llegeix el **sensor de mentida** a cada eix. Per defecte 0, 0 i 1, que és la placa plana damunt la taula |
| `--imu-temp <C>` | La temperatura que dona el sensor (per defecte 25) |
| `--imu-fail` | Un sensor que no contesta: `imu.read()` respon `E_IO` |
| `--env-celsius <C>` | La temperatura que dona el **sensor d'ambient de mentida** (per defecte 25) |
| `--env-humidity <%>` | I la humitat (per defecte 50) |
| `--env-fail` | Un sensor d'ambient que hi és i no contesta: `env.read()` respon `E_IO`, que no és el mateix que una placa sense sensor |
| `--no-bt` | **Una placa sense Bluetooth**: `IPlatform::bluetooth()` és `nullptr` i `stats` no té cap fila `radio.*` (docs/50) |
| `--bt-fail` | **La ràdio hi és i la pila no arrenca**: `keyboard_start` i `host_on` contesten fals i el prompt ho diu amb el motiu del HAL |
| `--bt-nomem` | **La ràdio no hi cap al primer intent i sí al segon** (0.200.70): `keyboard_start` refusa amb `last_refusal_was_memory()` cert una vegada i les següents funcionen, que és el que fa el xip quan el nucli reinicia la placa amb el muntanyís buit. És l'única manera de veure el reinici en silenci des del PC (docs/50, docs/75, docs/85) |
| `--wifi-nomem` | El mateix per a la ràdio del wifi, i és la banda amb vidre: amb aquesta línia es veu el cartell `Please wait` al mig del paper, la pàgina que torna i el commutador dels ajustos tornant a dir el que la persona va demanar |
| `--nomem-always` | **Una placa a la qual no li cap mai** (0.200.70): tots els intents es refusen amb la memòria, que és la branca de «no es pot aixecar». El que s'hi ha de veure és que **no hi ha un segon reinici** —una sola oportunitat— i que el sistema queda com era, amb la ràdio apagada i el motiu al registre |
| `--bt-scan <n>` | Quants aparells veu la **ràdio de mentida** en una exploració (per defecte 4). Amb `0` és una habitació buida i `bt host scan` torna una llista de cap línia |
| `--charge-done` | **Un cable amb la cel·la plena** (0.192.12): el cable hi és i el BQ25896 contesta `done`, o sigui que `charging` és fals i `on_a_cable()` cert — la figura de la barra ensenya les seves quatre barres i **la icona del port sí**. És el tercer estat que `--charging` no pot dir, i el cas que va fer que la icona del USB s'apagués amb el cable posat (docs/50, docs/85) |
| `--bt-connected` | **Un mòbil a l'altre cap del nostre teclat**: `keyboard_connected` és cert i `bt type` escriu en lloc de dir que no hi ha ningú |
| `--cannot-power-off` | **Una placa que no pot tallar la seva font** (0.191.9): `can_power_off` i `power_off` contesten fals, com una T5S3 amb el cable a dins o un ATOM. És l'única manera de provar que la targeta del sistema **no pinta** la clau de `Poweroff`, perquè tots els models amb vidre podien apagar-se |
| `--cannot-sleep` | **Una placa que refusa la baixada** (0.191.11): `sleep(kDeep, …)` contesta fals, com una T5S3 sense cap porta que es pugui armar, amb un `ext1` que el xip no pren o amb l'hora que ha passat mentre s'escrivia la sessió. És l'única manera de veure el camí de la negativa: el dibuix del son es treu, la pàgina de casa torna i el log diu per què |
| `--swbutton` | **Una caixa amb el cercle de sota el vidre** (0.190.288): `a_button_under_the_glass` és cert i la segona tecla del sistema —el mig de la franja de baix, que fa de *back*— existeix com a la T5S3. Cap model d'aquest emulador té el cercle, o sigui que sense aquesta línia el commutador de la pestanya Input no tindria cap tecla per provar (docs/50, docs/85) |
| `--bt-type <s>` | **El que aquell teclat escriu quan el vincle es fa**: els vuit bytes d'un report de boot, una tecla cada cop, pel camí de sempre (`host_sink` → `keys_arrived` → `shell::feed`). El retorn de línia no s'hi fingeix: una tecla que executés una comanda des de dins d'una altra tornaria a entrar al shell (docs/50) |
| `--run <id>` | Arrenca una app pel mateix camí que `run <id>` de la shell i **surt** amb el resultat: `0` si l'app ha acabat bé i `1` si no s'ha pogut arrencar, ha mort amb un error o ha sortit amb un codi diferent de zero |
| `--script <fitxer>` | Mode lot: executa ordres i surt |
| `--display` | **El vidre del model, que hi és sol**: el panell del Paper, 960x540 i quatre bits per píxel, en un buffer d'aquest costat (`emu::MemorySurface`), **i la capacitat `display` amb ell** —`sys.caps().display` diu la veritat, que no deia fins a la 0.19.0: el vidre hi era i l'emulador deia que no—. Qui ho diu és el model (`Model::glass`): el Paper en té i els ATOM no, i un `--display` a un ATOM es refusa dient que aquella placa no té pantalla. La bandera serveix perquè un guió digui que necessita vidre; el que apaga és `--no-display` (docs/30, docs/50) |
| `--no-display` | **Una placa sense pantalla, amb tota la resta del model**: només consola, i **sense el panell de l'emulador ni la vista de l'app** —ni els 246 240 B del canvas de la vista ni els 259 200 B de la imatge del panell ni els 518 400 B dels dos buffers de tinta, que no es creen. És el que vol una mesura que no és de píxels (docs/85) |
| `--gui-scale <1..4>` | **Quants píxels de la pàgina és un píxel de la finestra**, forçat: `1` és la pàgina tal com és i `2` és la pàgina a la meitat, encara que la pantalla la hi deixi sencera. Sense l'opció la finestra tria **l'escala entera més petita que hi cap** (1 a 4), que és el que fa que una pantalla petita ensenyi la pàgina sencera i no un tros. No canvia la pàgina (540×960): només com es veu (docs/85) |
| `--gui` | **Una sola finestra amb tot el que la placa té per tocar i per veure** (0.34.0). Si el model té vidre, **la pàgina en una finestra (SDL2, o X11 de reserva)**, pintada cada cop que el panell es pinta o una **fase del parpelleig** canvia —el mateix buffer del `MemorySurface` i **la pàgina com la dibuixa l'app** (540x960), amb els setze nivells en els colors del paper— i **les tecles al costat que diu el descriptor de l'entrada**, un botó per tecla del model; una placa sense pantalla en treu només les tecles, que és el que sí que té. La finestra ensenya **el que el vidre mostra** i no el que es va pintar, o sigui que el fantasma d'un `du` s'hi veu i el parpelleig d'un `gc16` o d'un `a2` hi passa per les seves fases. El ratolí és el dit a la pàgina i és el dit que prem a un botó. **L'emulador d'aquest build l'obre sol** (0.155.0, `LUNOK_GUI_BY_DEFAULT` a `platformio.ini`): un run sense arguments ja ensenya la pàgina, i `--no-gui` és la manera de tenir l'emulador de consola. **Una demanda i un defecte no són el mateix**: el `--gui` que s'ha demanat es refusa amb `--no-delay` i amb `--no-ink`, i el defecte que ningú ha demanat se'n va amb una línia (`gui: no window, --no-delay is an emulator without the times of the hardware`) i el run segueix; s'obre quan hi ha una pantalla on obrir-la i, si no n'hi ha, l'emulador ho diu i segueix sense finestra. **I s'obre abans que la placa arrenqui** (0.174.6): la finestra hi és —blanca, que és el que té un panell sense res escrit— abans de `kernel::boot`, o sigui que hi passen l'splash del boot, el seu parpelleig de `gc16` i després la pàgina del launcher. Fins a la 0.174.5 s'obria **després** del boot i tot el que el boot pintava anava a un vidre que ningú no veia (ho va veure l'amo, 10/11, docs/85) |
| `--no-gui` | **Cap finestra**, ni la del build (0.155.0): el run és la consola i, si vol la pàgina, `--dump`. És l'emulador d'una mesura i el que fa que un guió no depengui d'una pantalla on obrir-la (docs/85) |
| `--ink-refuse` | **Un vidre que diu que no com el panell de la Paper** (0.118.2): mentre la tinta del pintat anterior encara es mou, `flush` contesta **fals** amb el motiu del driver (`last_error()` = `the previous paint did not finish`), que és el que fa el controlador de debò quan un pintat arriba a mitges d'un altre. Serveix per provar els camins que esperen la tinta: sense aquesta bandera l'emulador sempre espera i un que no espera passa igual (vegeu `test_the_splash_waits_for_the_ink_of_the_page_before` i `test_a_page_the_panel_refused_is_painted_when_it_can`). **Necessita el temps engegat** (`--ink` o una prova amb `delays`): sense temps de tinta no hi ha res a refusar |
| `--no-ink` | **Un vidre que canvia píxels i no mou tinta**: una pintada és instantània i exacta, la pàgina és la que s'ha pintat sense res del que hi havia abans i **no s'envia res al bus**. És el que fan servir les proves —no paguen mig megabyte de buffers, ni mig segon de tinta, ni un segon de bus per pàgina— i el que queda si es vol comparar el dibuix amb el d'abans del model (docs/85) |
| `--touch` | **El tàctil del model, que hi és sol**: un GT911 en el marc d'aquesta unitat (540x960, dos dits) que **costa el que costa el bus** —400 µs per lectura sense dit, 1 830 amb un i 2 550 amb dos— i que **dona el marc una vegada**, amb la capacitat `touch`. Qui ho diu és el model (`Model::touch`): el Paper en té i un `--touch` a un ATOM es refusa. El que apaga és `--no-touch`, i llavors `IPlatform::touch()` és `nullptr`: la placa d'aquella prova no té xip, que és el que vol una prova que no és sobre el tàctil (docs/50, docs/85) |
| `--no-touch` | **Cap dit**: la placa del model no té panell (`touch()` és `nullptr`, la capacitat no s'anuncia) i no costa cap lectura (docs/85) |
| `--touch-scan <ms>` | Cada quant **mostreja** el panell: `0` és el del xip (10 ms). **És també el número amb què el nucli decideix quan li pregunta** (0.174.4, `ITouch::scan_ms()`), o sigui que un número més gran que el torn del nucli és un vidre que contesta «ningú» a qui el llegeixi a mà, que és el cas que es vol poder reproduir (docs/85). **Des de la 0.188.0 aquest número només mana en un vidre que no avisa**: amb la línia d'interrupció (el que té la placa per defecte) el nucli pregunta a cada torn i el model respon sense gastar bus quan no hi ha res (docs/50) |
| `--no-touch-int` | **El panell sense la línia d'interrupció** (0.188.0): el GT911 de la Paper té `INT` a GPIO36 i el fa servir per dir que un escombrat té un marc, i aquesta és la placa per defecte. Amb aquesta bandera el panell és el d'un driver que ha de preguntar el registre d'estat, que és el món de `--touch-scan` i on les lectures es compten com a `missed` (docs/50, docs/85) |
| `--no-delay` | **Cap espera**: el model del disc, del port, de la tinta i del tàctil és el mateix i el rellotge no es toca — ni el torn del nucli, que deixa de costar els 850 µs que costa a la placa (`kTurnOverheadUs`). És el que fa servir una prova o una mesura que no és de temps; un run amb `--gui` **no el pot** demanar (es refusa) i el run que no l'ha demanat es queda sense la finestra del build, dient-ho (docs/85) |
| `--lua-cpu <ns>` | Què costa **una instrucció de l'intèrpret** a 160 MHz: **60 ns** per defecte (el model; el número de la placa el diu `run luaperf` des de la 0.169.3, docs/95), i `0` perquè el codi de l'app sigui gratis, que és el que era l'emulador fins a la 0.29.0. Es divideix per la freqüència simulada, o sigui que a 240 MHz una instrucció costa 40 ns i a 80, 120 |
| `--verbose` | El log també surt per la consola, i amb ell **cada pintat del vidre**: `gui: paint 12,9 116x28 gld16` és la regió i la qualitat que s'ha demanat, que és com es comprova que un títol nou no repinta la franja sencera (0.85.2) |

En mode lot, cada app que arrenca es deixa acabar abans de la línia següent, i **també cada ordre que
treballa** (`wifi add`, `ntp`, `http`): una comanda que espera la ràdio tindria la línia següent
trobant-la ocupada, que és el que va passar quan només s'esperaven les apps (31/10). I després de
**cada** línia es donen dos torns, perquè el que es fa a final de torn —el llum, per posar un cas— hagi
passat abans de la línia següent; sense això un guió veia una placa que no pintava mai res (31/10). El límit és de
**60 s** per línia: una app que espera una tecla que no arriba no pot penjar el guió, i una pàgina de debò necessita fins al termini de 40 s del nucli més l'associació. Si el guió
arrenca una app que llegeix, l'entrada es pot encaminar per stdin, i ha d'arribar **mentre l'app ja
corre**:

```sh
printf 'run calculator\n' > /tmp/s.txt
( sleep 0.4; printf 'hola mon\r' ) | ./.pio/build/emulator/program --board m5stack-atom --script /tmp/s.txt
```

### La T5 E-Paper S3 Pro (0.192.4)

L'amo: *«Afegeix a l'emulador la placa T5S3 dels collons i parem de fer l'imbècil, no confio en tu amb els canvis, està clar que no fas el
que dic.»* I tenia raó que era la manera: cada arranjament del son s'havia de provar cremant flash, i mitja dotzena de defectes del retorn
d'un son no es podien veure enlloc.

`--board lilygo-t5s3-epaper-pro` és aquesta placa. **El que el model contesta com la placa** i no com era còmode:

| pregunta | la T5S3 | el Paper |
|---|---|---|
| `deep_powers_off()` | **fals** (el son és el del xip, amb la cel·la encesa) | cert (talla el corrent) |
| `can_sleep_on_idle()` | cert | cert |
| `can_nap()` / `the_console_can_wake()` | **fals i fals** (la consola és el USB del xip) | cert i cert |
| `a_button_under_the_glass()` | cert (el cercle del davant) | fals |
| `can_power_off()` amb `--charging` | **fals** (el BQ25896 sosté la placa) | — |
| `a_paint_is_work()` | **cert** (no hi ha controlador de panell) | fals |
| `rest()` del panell | **baixa els rails i la pintada següent els torna a pujar** | el controlador s'adorm i el que ve després es refusa |
| `wakes()` | `timer, clock, key and glass` | `timer, clock` |
| les tecles (`IInput`) | **una**: `right/down/simple`, i `keys_are_for_the_page` **fals** | tres: dial compost a la dreta, i la pàgina sí |
| `a_button_under_the_glass()` | cert | fals |

**Les tecles de cada model, senceres** (0.192.6): el comptador, la cara, el lloc, la mena i si les tecles caminen la pàgina. Abans la forma era **la del dial del Paper per a tothom** —tres llocs compostos a la cara dreta— i la T5S3 en sortia amb dues tecles que no té. Es llegeix des del prompt amb `button.list()`:

| model | `button.list()` |
|---|---|
| `lilygo-t5s3-epaper-pro` | `0 right/down/simple` + `1 front/centre/simple` (el cercle del davant, que és la tecla de sota el vidre) |
| `m5stack-paper` | `0 right/centre` · `1 right/up` · `2 right/down`, compostes |
| `m5stack-atom` i `-matrix` | `0 top/centre/simple` |
| `ttgo-t-koala` | cap |

**El que no hi és**: `lib/hal_t5s3` **no corre a l'emulador**. Epdiy, la forma d'ona del ED047TC1, el TPS65185 i els registres del PCF8563
segueixen sent només de la placa; el que sí que corre és **tot el que hi ha a sobre** —el nucli, el son, les portes, el vidre adormit, el
rentat, les sessions, la bateria— que és on eren els defectes.

**I els botons de la carcassa, que no són tecles** (0.192.7, l'amo: *«Part dreta: Botó RESET, Botó POWER, Ranura SD. Part esquerra: Botó
BOOT, Botó IO48 … Defineix sempre els botons i mostra'ls a l'emulador»*): cada model en declara la taula sencera —nom, cara, lloc i
**paper**— i la finestra en dibuixa un per botó, amb el nom a dins, a la columna de la seva cara i de dalt a baix. Abans la finestra només
sabia de tecles i els tres botons que no ho són no hi eren; i el `RESET`, quan hi era, només deixava una línia i no reiniciava res.

| botó | on és | paper | què fa a l'emulador |
|---|---|---|---|
| `RESET` | dreta, a dalt | `kReset` | el pin `EN` i prou: **no pinta ni un píxel** —ni `restarting…` ni `/res/splash/reboot.png`, que són del reinici del sistema i no del pin—, deixa anar la pàgina **sense comiats i sense desar cap sessió** (`shell::lose_the_page_to_the_pin`), perd els blocs de la RAM (`session::lose_every_block`) i arrenca el xip amb la causa del pin (`this boot is the reset pin`). Amb el xip adormit és una porta més del son (`WakeBy::kReset`) i el que torna és una arrencada, no un despert |
| `POWER` | dreta, a baix | `kKey` | la tecla del sistema de la T5S3 (`S3` de l'expansor): baixa i puja com qualsevol tecla, i el nucli la llegeix |
| `BOOT` | esquerra, a dalt | `kBoot` | el pin `GPIO0`: compta pulsacions perquè el xip adormit el vegi com una porta, i **no és cap tecla mentre la placa corre** |
| `IO48` | esquerra, a baix | `kNone` | **res**: al mapa del fabricant (`H752-01`) aquest IO és `EP_CKV`, el rellotge de files del panell, i no hi ha cap botó (docs/50) |

**I el vidre de la T5S3 es renta sencer a cada arrencada** (0.192.10, l'amo: *«Que aquest model SEMPRE al boot netegi la pantalla amb splash
hide (que neteja al màxim)»*): el model contesta `kCapWashAtBoot` —com el HAL de la placa, perquè el seu ED047TC1 guarda el fantasma del
que hi havia— i el boot hi fa un `splash hide` (el `gc16` del vidre sencer) abans de qualsevol targeta i de qualsevol pàgina, **quan hi ha
algú o una pàgina** (0.192.37): un despert per una alarma que torna a dormir no toca el paper, i el model no l'ha de rentar tampoc —si ho
fes, el panell de l'emulador es quedaria en blanc i la placa de debò també—. El Paper i els ATOM no la declaren i fan el de sempre:

```
[I][SPLASH] the whole glass, gc16, 307 ms: paper
[I][UI] this board cleans the whole paper and there is somebody in front: splash hide, gc16 of the glass
[I][SPLASH] /res/splash/boot-5.e4, 540x960 at 0,0, a plane of 259200 B
```

I el despert d'una alarma diu la seva, i el panell es queda amb la imatge del son:

```
[I][BOOT] back from a deep sleep, woken by the clock chip: an alarm, nobody in front, the glass is not touched
[I][UI] the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole
```

**El pin i el reinici són dues coses diferents, com al maquinari** (0.192.8): el reinici del sistema —la targeta de la barra, el
`reboot` del prompt— tanca la pàgina amb els seus comiats, desa les sessions, comet la botiga i **pinta el quadre** (`kReboot`); el
`RESET` de la carcassa és el pin `EN`, que no té temps de fer res de tot això. Un `RESET` amb la pàgina de casa a sobre deixa aquest
registre, i la cache que només era a la RAM es perd com al xip (`asks for 'state': 1024 B, made`):

```
reset: the pin EN of the case, and the chip starts again with nothing written
[I][MEMORY] the pin EN takes the memory: 4 session block(s) gone, nothing written
[I][APPS] home_eink dies with the chip: no goodbye and nothing written
lunokOS 0.192.8  lilygo-t5s3-epaper-pro (emulator)
[I][BOOT] the chip restarted and the power never went away: the reset pin
[I][SPLASH] /res/splash/boot-5.e4, 540x960 at 0,0, a plane of 259200 B
[I][POWER] this boot is the reset pin
```

Els models sense aquests botons (el Paper, els ATOM, el Koala) declaren només les seves tecles i la finestra no en dibuixa cap altre: una
caixa que no existeix no s'ensenya. `--verbose` deixa una línia per botó premut (`gui: button 0 (RESET) down`), que és el que distingeix
un botó que no fa res d'un botó que ningú no ha premut.

**I perquè el retorn d'un son es pugui veure en un sol run** calien dues coses que faltaven: `deepsleep` no ha de matar el procés quan el
xip ha reiniciat (`power::the_chip_restarted()`), i el rentat ha de deixar la seva línia (les pintades de `splash` no passen per
`display::present`, que és qui escriu `[D][GLASS] flush`). Amb les dues, el camí sencer es llegeix d'una tirada:

```
[I][BOOT] back from a deep sleep, woken by the clock chip: an alarm, nobody in front, the glass is not touched
[I][UI] the glass stays asleep: this run came back for an alarm, and the first page that needs it washes it whole
[I][SPLASH] the whole glass, gc16, 320 ms: paper
[I][UI] the page of alarmtest wakes the glass: washed whole with gc16 before it draws
[I][POWER] the board was asleep 8 min 46 s (21:52 UTC → 22:01 UTC): the cell 4170 → 4170 mV and 97 → 97 %, and 0 mAh gone = 0 mA on average
```

**Com es fa dormir i tornar en un run**: un guió amb una app que armi una alarma amb `raise` i després `deepsleep`. El temps s'accelera
amb `--time-scale`, i compte amb la baixada: costa uns segons de debò, o sigui que a 40× se'n mengen gairebé dos-cents de simulats i
l'alarma ha de ser més enllà (deu minuts van bé).

## El disc de treball

**El disc de l'emulador és el del seu build, `build/disk/emulator`**, i el camí li arriba compilat
(`-DLUNOK_DISK_DIR` a `platformio.ini`), o sigui que dos builds no comparteixen disc i l'emulador no llegeix el
que les proves acaben d'escriure. `/littlefs` és `data/` i prou —`/littlefs/res` és `data/res`—, i el que una
app escriu va a `data/data/<id>/`, que és estat i no codi i per això és al `.gitignore`.

**L'emulador porta totes les apps d'`apps/`** (8/11, l'amo: *«afegeix totes les apps a l'emulador»*). Fins avui en
portava una —el llançador, que és l'app amb què arrenca i que ha de ser al disc que llegeix— i la resta quedava
fora, o sigui que un emulador acabat de fer ensenyava una graella d'una cel·la (`no apps` a `apps` i `no such app` a
`run`). Ara l'entorn `emulator` diu `custom_apps_in_disk = yes` i, com que l'emulador **no té placa**, el filtre de
`tools/make_disk.py` les hi posa totes: **11 carpetes, 51 fitxers, 398 951 B** mesurats el 10/11 a `apps/` (about,
calculator, editor, fonts, home_eink, luaperf, reader, shell, timeclock, tz i wipe) i **73 fitxers i 2 098 449 B**
d'imatge segons la línia del mateix `make_disk` (`build/disk/emulator is 2098449 B in 73 files, 11 apps, linked to
apps/`). Hi van **enllaçades** i no copiades (`os.symlink`, i el
emulador el segueix perquè usa `stat()`), o sigui que **editar una app es veu al run següent sense refer el disc**, i
una app nova a `apps/` hi és amb un `pio run -e emulator` i sense tocar cap línia de configuració. Les plaques no
són així i no poden ser-ho: la seva imatge és el sistema sol, i la Paper nomena les seves set perquè 4 MB de
LittleFS no hi caben (docs/70).
**I durant el desenvolupament la targeta és el propi repositori** (0.118.3, quan la imatge de les plaques va
deixar de portar apps): `--sd .` posa `apps/` de l'arrel a `/sd/apps` i l'emulador executa el que hi ha al
repositori sense copiar res ni refer el disc —`--flash build/disk/m5-paper-idf --sd .` i el lector arrenca
l'app del dia—. És el camí per provar una app a l'emulador quan el disc que es llegeix és el d'una placa, que no en
porta cap (`repo install` i una targeta pròpia amb `--sd <dir>` són els altres dos, docs/70).
A part del disc hi ha les memòries que **no són un volum**, i totes viuen en un sol directori
(`--state emulator`, per defecte):

```
emulator/
  nvs/…                 el magatzem clau-valor (avui un fitxer per clau)
  rtc.bin               la memòria RTC del xip, 7 168 B, binària
  fram.bin              la FM24C02 del Paper, 256 B, binària
  clock.bin             l'hora que el xip recorda: època en ms i el rellotge del PC que la va escriure
  sd/                   la targeta, quan aquest directori existeix
```

El magatzem clau-valor **no és a dins del disc** perquè a la placa tampoc no ho és: la NVS és una
partició pròpia i no un fitxer que es veu a `/littlefs`. La seva mida a la placa la diu
`partitions.csv` (16 KB); aquí és un arbre de fitxers i no té sostre, i `stats()` ho diu tornant 0.
**La NVS és flash i sobreviu sempre**: el que hi escriu una execució ho troba la següent, i des de la
0.59.0 el que hi ha és també **la xarxa**: `nvs/lunoknet/ssid` és el registre del sistema i
`nvs/wifidrv/pass` fa el paper del blob del driver —a la placa la contrasenya és dins de l'NVS del
driver i el registre propi només guarda el nom— (docs/50, docs/70). `wifi` després d'un reinici diu el
nom que es va desar, i `wifi forget` esborra el nom i deixa el blob, que és el que fa
`own_record_erase()` a la placa.

**Les altres memòries són fitxers binaris de la mida exacta del maquinari**, i es mantenen entre
execucions com la memòria d'un aparell (`emu/memories.h`):

| Fitxer | Mida | De qui és | Quan es perd |
|---|---|---|---|
| `rtc.bin` | **7 168 B** | la memòria RTC lenta del SoC (docs/50) | amb el corrent: `--persist` la conserva (un reinici no apaga el domini del RTC) i sense l'opció s'esborra a tots quatre models, perquè una execució de l'emulador és una placa desendollada — la pila de darrere el rellotge guarda l'hora de `clock.bin` i no aquesta memòria (0.189.180) |
| `fram.bin` | **256 B** | la FM24C02 del Paper (docs/50) | **mai**: una memòria ferroeléctrica no és volàtil |
| `clock.bin` | **16 B** | l'hora que el xip o la pila recorden (docs/60) | quan la placa no té pila darrere el rellotge i el run no diu `--persist`: llavors no es llegeix i l'època val 0 |

L'hora **no és dins de `rtc.bin`**, perquè no és un byte de la memòria del xip: és el que un xip amb
pila de botó compta mentre la placa és morta. El fitxer porta l'època i el segon del PC en què es va
escriure, i en llegir-lo l'emulador hi suma el temps que la placa ha estat desendollada — que és
exactament el que fa la pila (docs/60).

**Els fitxers els crea l'emulador sol, i només els que el model té** (`emu/model.h` és l'única llista de
què porta cada placa): un ATOM té `rtc.bin` i, si el run va arribar a saber l'hora, `clock.bin`; un
Paper té `rtc.bin`, `fram.bin`, `clock.bin` i la targeta. Un model sense FRAM no rep `fram.bin`, i
`emu::fram()` torna `nullptr` — el mateix que una placa sense aquest xip.

O sigui que una execució de l'emulador és un **cicle d'alimentació**: `emu::power_cycle()` esborra la
RTC del xip. Amb `--persist` el cicle és un **reinici** i no un cicle d'alimentació —el domini del RTC
no s'apaga— i la RTC es conserva a tots sis models; la NVS i la FRAM no canvien mai, perquè són
flash i ferrita. **I la pila de darrere el rellotge no hi té res a veure** (0.189.180): el que la
BM8563 recorda és **l'hora**, que va a `clock.bin`, i la RAM del RTC és del xip i mor quan la placa es
desendolla; o sigui que el Paper tampoc no la conserva entre dues execucions. És el que fa que
l'arrencada pugui dir d'on ve (`[I][BOOT] a new run` / `the chip restarted` / `comes back from a deep
sleep`), amb els quatre bytes que el nucli deixa al començament de `/rtc` (docs/60, docs/70).

**La memòria i el rellotge són dues coses diferents**, però totes dues tenen el mateix patró: l'emulador
no té la BM8563 i el que fa és el que fa el xip que sí que hi és. L'època surt de `--now` quan el run
la diu; si no, surt de `clock.bin` quan la placa té pila (el Paper, amb `source` = `"rtc"`) o quan el
run diu `--persist` (a l'ATOM, amb `source` = `"soc"`, que és el comptador del SoC que sobreviu a un
reinici); i si no hi ha cap de les dues, val **0** i `source` és `"none"`, que és una placa que ningú
no ha posat (docs/60). El contingut de `/rtc`, que una app pot llegir i escriure, és memòria del xip i no de la pila: només
sobreviu amb `--persist` (0.189.180).

**I el servidor de l'hora de l'emulador diu l'hora d'aquest PC** (0.189.142): `net.ntp` i `ntp` del prompt acaben en un
`ntp_synced` de mentida, i fins aquí responia **una època fixa** —1 700 000 000, el catorze de novembre de 2023, l'àncora del
projecte del Paper—, o sigui que una persona premia Sync a la pàgina de la zona horària i llegia *«tz: synced 2023-11-14
22:13»* amb el seu rellotge al 2026. Ara respon el rellotge del sistema de la màquina (`system_clock`, no el comptador que no
salta), i **`--now` continua manant**: un run que diu quin dia és també li diu al servidor, perquè una placa i un servidor que
no concorden són dues hores al mateix vidre (la mateixa regla que `--battery-mv` mana sobre la cel·la de la màquina).

**La targeta la posa l'emulador sol si el model té ranura**: un Paper arrenca amb `emulator/sd` creat, o
sigui que `/sd` hi és i el muntatge i la capacitat `sd` també, com a la placa de debò. Un ATOM o una
Matrix no tenen ranura i no reben res; i si el directori s'esborra, la ranura queda buida i `/sd`
desapareix, que és el cas d'una targeta treta (docs/70). `--sd <dir>` canvia el directori (i també
s'hi crea). Amb la targeta posada, `cfg auto` hi desa els ajustos, i això és el que fa que el camí de
la targeta es pugui provar sencer al PC.

**I les apps d'aquest emulador són les del disc, una vegada** (8/11, i el 10/11 les va tenir també a la targeta —fins
que l'amo les va fer fora l'11/11: *«treu les apps del SD per ara»*—). Les porta el disc de la flash
(`custom_apps_in_disk = yes`, enllaçades a `apps/`), i la targeta del slot és un directori d'aquesta màquina que ningú
omple pel build: el que hi hagi, hi és —una app de `repo install`, `cfg/`, `http/`, `fonts/`—. **El resultat és
`apps` amb onze noms i el llançador amb deu cel·les** —ell no es llista a si mateix—; quan la targeta també en portava,
eren vint-i-dos noms, cada app dues vegades amb el `*` i la paraula `[card]` a la de la targeta
(`*about  About-SD  [card]`), i el llançador tenia vint-i-una cel·les en dues pàgines. La porta sap ensenyar les dues
bandes; el que no ha de fer és inventar-se'n una.

**La bateria a l'emulador ve de fora, i ve sola**: a la placa és un divisor connectat a un pin, i aquí no hi ha
ADC; el que hi ha és **el `%` d'aquesta màquina** (`/sys/class/power_supply/*/capacity`), que un model amb
indicador es presta a l'arrencada sense que ningú ho demani i que passa per la corba de la cel·la del
Paper. Una màquina sense bateria (un sobretaula) deixa la cel·la al **seu càrrec nominal, 3 700 mV**, i ho
diu; `--battery-mv` hi posa el número que vulguis i mana sobre el préstec.

Un emulador que vulgui el seu propi disc (una prova, un joc de dades) diu `--flash <dir>` i posa el volum
allà. `tools/sync_emulator.sh` i la tasca **lunokOS: seed emulator disk** segueixen funcionant per a
aquest cas, però amb el disc real (`data/`) ja no fan falta.

L'espai també és el de la placa. `fs.space('/sd')` diu **16 GB** (el que queda de debò al disc del
PC és el lliure, i el que en falta es mostra com a ocupat), i `fs.space('/littlefs')` o `/data`
diuen la partició del model (`Model::disk_bytes`) amb el que sumen els fitxers com a ocupat. Mesurat
a l'Atom el 31/10: `/data littlefs rw  915701 of 917504 B free` (1 803 B dins del disc).

Es pot editar amb qualsevol editor. Es pot esborrar per començar net. Es pot versionar un joc de
proves petit dins del repositori i deixar la resta fora del git.

Per tenir-hi les apps d'un build que les porti, es copien un cop:

```
tools/sync_emulator.sh
```

Fa el mateix que `mkdir -p emulator/littlefs && cp -rL build/disk/emulator/apps emulator/littlefs/`, però
**esborra primer** `apps/` i `res/` del disc de l'emulador: és una còpia, no una fusió, i una app treta de
`apps/` ha de desaparèixer també d'aquí. També hi ha la tasca de VS Code **lunokOS: seed emulator disk**.
**El disc de l'emulador no en té, d'`apps/`** (0.88.2), o sigui que amb el disc per defecte aquest script no hi
posa cap app i ho diu.

**Per què cal recordar-ho** (només per a un emulador que copiï el seu disc, `--flash emulator/littlefs`):
editar una app a `apps/` **no canvia res** en aquella còpia; el que corre és el disc de treball.
Amb el disc del build —el camí per defecte, `build/disk/emulator`— això no passa, perquè les seves
apps són enllaços al repositori.

## Una sola sortida, i en ordre

El nucli escriu les seves línies amb `printf` i la consola amb `IConsole::write`. A la placa les dues
surten pel mateix UART, o sigui que l'ordre és l'ordre en què s'han escrit; a l'emulador són dos fluxos
diferents i les línies de l'arrencada sortien **després del prompt** i després del que havia escrit una
app (mesurat l'1/11). La consola de l'emulador buida `stdout` abans d'escriure, i així el que es veu és el
mateix que veuria una persona amb la placa endollada (docs/85).

## Temps virtual

El rellotge de paret i el monòton avancen de pressa quan hi ha `--time-scale`, però **el sistema no ho
sap**: la cua d'alarmes, el son i els torns es comporten igual.

- `--time-scale 1000` amb una alarma a les 6:00 del dia següent: es veu disparar en menys de dos
  minuts de rellotge de paret.
- `--now` fixa l'arrencada, que és el que fa que una prova sigui reproduïble. Sense `--now` el
  rellotge de paret val **0** i diu que no en té, que és el cas de la placa abans que algú posi
  l'hora (docs/60).
- Els temporitzadors de maquinari no existeixen: n'hi ha prou amb el rellotge del PC.

## Mode lot

`--script guio.txt` llegeix ordres com les del prompt (`run epub`, `ls /apps`, `alarms`…) i, en
acabar, surt amb codi:

| Codi | Vol dir |
|---|---|
| `0` | Tot ha anat bé |
| `1` | Una ordre ha fallat, una app ha mort o ha sortit amb un codi diferent de zero, o una línia no ha acabat dins del límit |
| `2` | Els arguments no s'entenen |

No hi ha cap codi més: una ordre o una app que falla fan **1**, i no hi ha cap `3` al binari. La
comprovació és la mateixa que fa la shell amb una persona: `luabind::failed()` i el codi de sortida de
l'app, i una línia que no acaba en **60 s** també és un `1`.

Això és el que fan servir les proves del nivell «app»: un guió, una app de prova i un codi de sortida.
Res de comparar text a ulls.

## La finestra: mirar el vidre en lloc d'endevinar-lo (1/11)

Sense finestra, el vidre de l'emulador és un buffer que només veuen les proves. Amb **`--gui`** el mateix
buffer es copia a una finestra **SDL2** —o X11, si el build no té SDL2— cada cop que el panell es pinta
—es pregunta pel comptador de pintades del `MemorySurface`, o sigui que un torn sense pintada no costa ni
una conversió— i el que l'app ha dibuixat es veu:

```
$ .pio/build/emulator/program --board m5stack-paper --gui --script guio.txt
gui: the page 540x960 is in a window at half, one pixel of the window is 2 of the page
```

- **La finestra és SDL2 i té X11 de reserva**: el codi viu darrere de `-DLUNOK_GUI_SDL` o de
  `-DLUNOK_GUI_X11`, i `tools/select_gui.py` tria el primer que troba. Amb SDL2 la mateixa finestra
  funciona a X11, Wayland, macOS i Windows; Xlib continua sent el camí de les màquines POSIX que no
  tenen SDL2. Es pot forçar amb `LUNOK_GUI=sdl`, `LUNOK_GUI=x11` o `LUNOK_GUI=none`; per a una còpia de
  SDL2 que `pkg-config` no conegui, `SDL2_CFLAGS` i `SDL2_LIBS`. El selector mira `sdl2-config`, després
  `pkg-config` i, si no hi són, aquestes dues variables. Sense cap de les dues, l'emulador compila i corre
  igual, dient que no té finestra. A Debian/Ubuntu la dependència de desenvolupament és `libsdl2-dev`; a
  macOS, `brew install sdl2`; a Windows, un SDL2 amb `sdl2-config` al `PATH` (MSYS2) o els dos camins i
  les dues llibreries a `SDL2_CFLAGS`/`SDL2_LIBS`.
- **La geometria no depèn del backend**: els colors del paper, `gui_expand`, `gui_page_point`, l'escala
  que hi cap i la geometria de les tecles viuen a `gui_common.cpp`, i el backend només obre la finestra,
  dibuixa i tradueix els esdeveniments. Les proves de `test_ui` en proven la part que no necessita
  pantalla. `pio test` no enllaça ni SDL2 ni X11: compila el backend buit de `gui_none.cpp`.
- **El que encara és POSIX**: la consola (`termios`/`select`) i el disc (`dirent`/`statvfs`) no són
  portables encara; SDL només és la finestra. La fase següent és la capa d'amfitrió comuna per a
  consola, fitxers, rellotge i bateria, amb una implementació Win32 a més de la POSIX. Fins que hi
  sigui, l'emulador corre sencer a Linux i macOS, i a Windows només quan aquestes peces hi hagin estat
  portades.
- **La finestra ensenya la pàgina, no el vidre ajagut**: el `MemorySurface` viu en el marc en què l'app
  dibuixa (540 × 960 amb la pàgina de fàbrica), i la finestra fa el mateix. El vidre físic és 960 × 540 i
  el gir és cosa del conductor; si el gir canvia el marc de la pàgina, **la finestra es torna a obrir amb
  el marc nou** en comptes de quedar-se amb l'últim fotograma (2/11).
- **I ensenya el que el vidre mostra, no el que es va pintar** (`shown_bits()`): amb el model de tinta,
  el fantasma d'un `du` i el gra s'hi veuen, que és exactament el que una persona tindria a les mans. Amb
  `--no-ink` els dos buffers són el mateix i la finestra ensenya la pintada neta.
- **L'escala la tria la finestra, i la diu**: el gestor de finestres no dona una pàgina de 960 punts
  d'alçada, i una pàgina retallada pel marc és pitjor que una pàgina sencera a la meitat. La finestra
  agafa **l'escala entera més petita que hi cap** (1 a 4, amb marge per a la barra del gestor) i ho diu a
  la primera línia: en aquesta màquina, 540 × 960 queden en **270 × 480** i cada píxel de la finestra és
  un bloc de 2 × 2 de la pàgina. **`--gui-scale <1..4>` força una escala concreta** —`2` és la pàgina a la
  meitat— encara que la pantalla la hi deixi sencera, i la finestra ho diu igualment. El pas de quatre bits
  a píxel i l'escala són la funció pura (`emu::gui_expand`) i la tria ho és també (`emu::gui_fit_scale`),
  totes dues amb prova a `test_ui`, perquè és la part que es pot provar sense pantalla.
- **La finestra de prova no és la de l'usuari** (2/11): amb l'backend X11, `--gui` necessita un
  `DISPLAY` —Wayland té el seu `WAYLAND_DISPLAY` i SDL2 el tria sol—, i el que rep una prova ha de ser
  **un X propi de la prova**, no el de la persona que treballa. La manera curta és `xvfb-run`, que encén
  un X virtual, hi apunta `DISPLAY` i el tanca en sortir:

  ```sh
  xvfb-run -a -s "-screen 0 800x600x24" ./.pio/build/emulator/program \
    --board m5stack-paper --gui --run editor
  ```

  Per a una sessió amb captures o clics, s'encén `Xvfb :99` a part i s'hi executa l'emulador amb
  `DISPLAY=:99`; així no es mou el ratolí de l'usuari, no es roba el focus i no s'hi obre cap finestra.
  La mida de la pantalla virtual decideix l'escala automàtica (800x600 deixa la pàgina a la meitat;
  1920x1080 la deixa sencera), o sigui que una prova gràfica ha de fixar la mida que vol o passar
  `--gui-scale`. `pio test` no obre cap finestra: no enllaça SDL2 ni X11.
- **Un gir de la pàgina torna a obrir la finestra** (2/11): si `ui.rotation` canvia el marc del vidre,
  `gui_show` tanca la finestra i l'obre amb la pàgina nova —les tecles i l'escala demanada no canvien— i
  la pàgina girada torna a prendre l'escala que hi cap. El que no es fa és deixar l'últim marc congelat a
  la pantalla mentre el vidre ja és un altre rectangle (docs/30, docs/85). **I el gir viatja amb la
  pàgina** (0.190.283): `gui_show` en rep els graus perquè el ratolí pugui desfer'ls, i no cal preguntar-li
  res al nucli.
- **Tancar la finestra acaba el run**, com tres ESC.
- **El ratolí és un dit** (0.32.0): la finestra és el vidre i el vidre d'aquesta placa s'hi toca. Prémer el
  botó esquerre és el dit que baixa **al píxel de la pàgina** que hi ha sota el punter, moure'l amb el botó
  premut és el dit que es mou i deixar-lo anar és el dit que puja (`emu::Gt911Panel`, el mateix xip que
  llegeixen les proves). Amb escala 2, el píxel de la finestra és un bloc de 2 × 2 de la pàgina i el dit
  cau **al mig del bloc** (`emu::gui_page_point`, amb prova a `test_ui`); un punter fora de la pàgina
  s'enganxa a la vora.
  Sense `--touch` no s'hi envia res.
  **I amb el vidre girat el ratolí hi arriba igual** (0.190.283): el xip del model compta en el marc del
  panell —540x960, el d'`emu::Gt911Panel`, sempre— i la pàgina apaïsada és un altre rectangle, o sigui que
  el punt del punter, que és el de la pàgina, es camina enrere el quart de gir que el nucli li aplica al dit
  (`gui_page_turn` i `gui_chip_point`, les quatre cantonades copiades de `kernel::orientation::turn` perquè
  el HAL és a sota del nucli). Fins a la 0.190.282 una pàgina de 960x540 deixava anar el clic amb una línia
  —*«the page is 960x540 and the touch panel counts in 540x960»*— i des d'aleshores el dit cau a la tecla
  que s'hi apunta: mesurat amb el teclat apaïsat de `btkbd` a la finestra, tres tecles de la banda i
  l'<intro> que buida la caixa. **El que el ratolí no pot fer és un pessic de dos dits**: això és del test o del guió.
  **Un clic és un dit i no un marc**: el xip escombra cada deu mil·lisegons i qui no hi és en un escombrat no
  hi és enlloc, o sigui que l'emulador guarda el toc fins que una lectura se l'emporta i la cua del nucli
  s'escurça a vint mil·lisegons amb la finestra oberta (0.83.0). Mesurat a la banqueta, dotze clics de 90 ms
  sobre la mateixa tecla del teclat: **una lletra abans de les tres arregles i deu ara**, amb una tecla
  premuda 1,8 s que escriu **una** lletra i no una ratxa. Les dues que falten són clics que entren plegats
  al panell mentre una escriptura del vidre té el fil (docs/90).
- **La finestra és una placa i no un full blanc** (0.35.0): la pàgina és el panell i és clara; tot el que no
  és la pàgina —la tira de les tecles i el que queda de finestra— es pinta amb el **gris fosc de la carcassa**,
  i els botons són grisos amb el text clar. Un botó **premut es pinta amb el color del paper**, o sigui que un
  clic té una resposta que es veu; i amb `--verbose` cada tecla deixa una línia (`gui: key 0 (Centre) down` i
  el seu `up`), que és el que distingeix un botó que no fa res d'un botó que ningú no ha premut.
- **Les tecles, a la mateixa finestra** (0.33.0 → 0.34.2): el vidre a la pantalla no deixa prémer el dial, i
  la tira de tecles demanava una tecla que ningú no podia donar. Ara hi ha **un botó per tecla del model** dins de la
  finestra del vidre, col·locat **on ho diu el descriptor de l'entrada**: `IInput::face()` dona la cara de la
  tecla i `IInput::spot()` la seva posició, i l'emulador en fa una **columna a aquell costat** —el dial del
  Paper és a la cara **dreta**, amb `Spot::kUp` a dalt i `Spot::kDown` a baix (docs/50)— o una **fila sota la
  pàgina** quan la tecla és a la cara de dalt, com la d'un ATOM. És **la mateixa finestra que el vidre**: la
  pàgina es pinta al costat que les tecles deixen lliure i no hi ha res a col·locar ni dues coses per mirar;
  una placa sense vidre té les tecles i el llum (0.179.17, la bala de sota).
  Prémer és `press_key(key, true)` i deixar anar `press_key(key, false)` —el camí de la prova i del guió— i
  el botó es pinta ple mentre és premut, perquè una tecla que baixa i puja sense dir res no es comprova a
  l'ull. **Un clic a un botó és una tecla i un clic a la pàgina és un dit**, i és la posició del punter la que
  ho diu. Els botons es mesuren en píxels de finestra i no de pàgina, o sigui que no s'encongiran amb
  l'escala; **els buits entre botons no premen res** i el mapa del clic a tecla (`emu::gui_key_at`) té prova
  a `test_ui`.
- **El signe d'una tecla és un dibuix** (0.85.1): les tres del dial deien `Up`, `Centre` i `Down` amb la
  taula de la barra, i una paraula dins d'un botó de vuitanta píxels fa que la finestra sembli un formulari.
  Ara `gui_key_icon` dona el signe com a **runs d'un píxel** —una fletxa amunt, un **cercle farcit** i una
  fletxa avall— i el SDL i l'X11 el pinten igual, o sigui que el dibuix i el mapa del clic surten de la
  mateixa casa. Una placa d'**una sola tecla** no en té, de signe: allà el botó és tot el costat i es queda
  la paraula. I els botons són de **quaranta per quaranta amb sis de buit** (eren vuitanta per
  cinquanta-quatre amb vuit): el que cal amb un ratolí és que la columna no es mengi la pàgina.
- **Els llums de la placa, a la finestra** (0.179.17, l'amo: *«l'emulador d'atom matrix i d'atom lite han de tenir
  els leds corresponents a la seva finestra del emulador (ja tenen el botó) tal i com es fa amb el m5paper»*). Un ATOM
  Lite és **un** WS2812 i un Matrix **vint-i-cinc** en cinc per cinc, i la finestra els ensenyava el botó i res més: la
  cara de la placa era mitja. Ara la finestra té **tres parts** —el vidre, la tira de llums i les tecles— i la tira és
  **sota la pàgina i sobre la fila de tecles**, que és l'ordre de la cara de la placa: el panell a dalt i el botó a
  sota. Una placa sense vidre (ATOM, Matrix, T-Koala) la té a dalt de tot, i una sense cap llum (el Paper) no en té.
  - **Cinc a cada fila i tantes files com calgui**: vint-i-cinc és el quadrat del Matrix i un és un sol punt, tots dos
    amb la mateixa mida de punt (dotze píxels de finestra, quatre de buit i sis de marge), o sigui que el llum d'un
    Lite no s'encongeix amb la pàgina perquè no n'hi ha, de pàgina. La geometria és **pura** (`emu::gui_lights_height`,
    `gui_lights_width` i `gui_light_place`) i té prova a `test_ui`;
  - **el color és el del marc que la tira ha enganxat**, no el que el nucli està animant: `FakeLed::show()` és qui ho
    envia a la finestra, igual que el vidre només es copia quan el panell pinta alguna cosa;
  - **i la finestra és una foto del panell a les fosques, amb el sostre de la placa com a exposició** (0.179.20): el
    sostre del Matrix és **vint**, i pintar el byte tal com arriba feia que el llum més fort que aquella placa pot donar
    —(20, 20, 0)— fos **més fosc** que el gris d'un llum apagat —#242424, trenta-sis—, o sigui que el cinc per cinc
    sortia com una graella de forats i no com un panell encesos (l'amo: *«no veig que l'app rainbow funcioni»*). El que
    la finestra pinta és `v * 255 / led_max()`, o sigui el llum a dalt de tot de la placa com un color sencer, i un llum
    apagat és **#0A0A0A**, més fosc que el sostre. **El número que llegeix una prova no canvia**: `emu::led_pixel` torna
    el que la tira va rebre —(20, 0, 0) per a un `led ff0000`— perquè una finestra és una foto i no una mesura;
  - **i el que la finestra no pretén** és el mapa físic del xip: numera els llums **fila a fila des de dalt a
    l'esquerra**, que és el número que `led.pixel` pren (docs/30). L'emulador té el mateix sostre de canal que la placa
    —vint— i per això un `led ff0000` al prompt del Matrix és un vermell de (20, 0, 0) també aquí;
  - **una placa de només llums té finestra**: la regla que obria la finestra mirava les tecles, i el T-Koala —cap
    tecla, un LED verd— no en tenia cap i el seu llum no es veia enlloc. Ara la finestra és el que la placa té: el
    vidre, els llums, les tecles, i la combinació que sigui (trobat a la finestra, el 12/11).
  - **i per mirar-s'ho hi ha una app**: `apps/rainbow` és l'arc iris del Matrix (0.179.18, docs/40) i la manera curta
    de tenir el panell encès a la finestra és `--board m5stack-atom-matrix --gui --run rainbow`, o `--board
    m5stack-atom` per veure el mateix camp en un sol llum. Al Matrix l'app ja és **a la imatge de la placa**
    (`custom_apps = rainbow`, 0.179.19, docs/70) i al PC és al disc que l'emulador obre, amb totes les altres; el Lite
    la rep amb `repo install` o amb el mateix `custom_apps` al seu entorn.
  - **un clic del ratolí dura almenys un torn** (0.179.21): les tecles es mostregen un cop per torn i el ratolí baixa i
    puja dins del mateix bombament de la cua —un clic ràpid, i el d'un guió és instantani—, o sigui que la finestra li
    dona **quaranta mil·lisegons** de baixada (`kClickHoldMs`) abans de deixar-la anar, i el bombament és qui l'aplica.
    És cosa de la finestra i no de la banda: una prova fixa el nivell que vol i no se li imposa cap terra. Mesurat a la
    finestra: un clic instantani arriba a l'app en **118 ms** —quaranta del terra, quaranta del frame de l'app, la resta
    de la finestra i del model— i una premuda mantinguda en **26 ms**.
  - **i una cosa que el cas de la suite va ensenyar**: `emu::advance_ms` mou el rellotge **de la placa** —el que
    llegeixen `led` i les alarmes— i `sys.time_ms` és `pal::system().millis()`, que al PC és el comptador real de la
    màquina. Una app que compta mil·lisegons es fa avançar **amb torns** (un torn és un mil·lisegon) i no amb
    `advance_ms`, que li mou un rellotge que no llegeix.

- **El que no s'hi veu**: el **temps** de la tinta, que només es nota perquè la finestra s'espera i el
  prompt no torna —el número es llegeix amb `stats` o pintant una pàgina sencera, no a l'ull—, i el moviment del
  pigment dins de cada moment (la finestra ensenya blanc, negre i la imatge, no els passos entremig). Per
  això la finestra serveix per **veure què dibuixa una app**, i el que es veu a l'ull continua essent el de
  la placa (docs/95).

## La tinta del vidre: la pàgina que ningú ha vist (1/11)

Un panell d'e-ink no encén píxels: mou pigment. El que hi havia **no desapareix en una pintada**, i
només les qualitats que netegen (`gc16` i companyia) tornen la pàgina. L'emulador ho simula amb una taula i
una barreja d'enters (`lib/hal_emulator/src/emu_ink.cpp`):

| Qualitat | Quant tarda | Què deixa | Blincades |
|---|---|---|---|
| `gc16` | **450 ms** | res: neteja, i la brutícia del píxel torna a zero | **quatre** (negre, blanc, negre, blanc) |
| `gl16` | **450 ms** | res: neteja | **dues** (negre, blanc) |
| `glr16`, `gld16` | **450 ms** | **un setzè** del que hi havia, i deixa un punt de brutícia: no parpellegen i, per això mateix, no tornen la pàgina | cap |
| `du` | **120 ms** | **casi un terç** del que hi havia (cinc setzens), i deixa un punt de brutícia | cap |
| `du4` | 120 ms | **set setzens**, i el doble de brutícia | cap |
| `a2` | 290 ms | gairebé res | **dues** (blanc, negre) |
| `init` | 2000 ms | tot, i la brutícia del panell sencer | **quatre** |

- **El rastre és el que hi havia i no una boira**: el que queda és una part del camí que el píxel hauria
d'haver fet, o sigui que **el fantasma d'una pàgina de setze nivells és aquella pàgina a menys
contrast** —el fosc encara fosc, el clar encara clar— i el d'una pàgina plana és una pàgina plana una mica
grisa. És el que es veu al vidre: una foto redibuixada deixa la foto, i un text redibuixat deixa el text.
La prova que ho separa és `test_the_trace_of_a_rich_page_is_richer_than_a_flat_one`: un esglaó de setze
nivells pintat amb `du` deixa **cinc nivells** de recorregut a les bandes, i la mateixa pintada sobre una
pàgina plana en deixa **zero**.
- **La brutícia s'acumula, té sostre i no es guanya pintant el mateix** (0.200.59, l'amo: *«l'emulador exagera molt la
  brutícia»*): each quick paint adds a sixteenth of dirt to a pixel that **has moved** —a paint that writes the level the
  pixel already shows moves no pigment and leaves nothing, o sigui que una caixa repintada quatre vegades amb el mateix
  paper no acumulava quatre setzens de foscor per res—, i el píxel en guarda com a molt **quatre**. Aquella brutícia compta
  **un setzè per cada quatre de brutícia** (`dirt >> 2`) en el rastre d'una passada i cap passada ràpida en conserva més de
  **vuit**. Fins a l'11/12 comptava **tres setzens** de vuit possibles i en podia conservar **deu** de setze —més de mig
  panell, que no és cap passada ràpida—, i era el que feia que l'emulador ensenyés una pàgina molt més bruta del que aquest
  vidre és (l'amo: *«el refresc del panell de tinta exagera massa els redibuixats i la brutícia. Ha de ser realista»*).
  **No es congela**: una pàgina que es queda quieta no és una pàgina, i el que fa el vidre és embrutar-se; una de `gc16`
  torna la brutícia a zero.- **No parpellejar té un preu, i és el que el sistema paga** (0.88.18): `glr16` i `gld16` són les
  qualitats amb què una app presenta la seva pàgina, amb què la barra repinta una caixa de l'hora i amb
  què es renta la banda del teclat —**perquè no parpellegen**, que és la regla d'aquest projecte—, i una
  forma d'ona que no parpelleja tampoc no es recupera la pàgina: aterra a prop del nivell i no al nivell.
  Deixa **un setzè** del que hi havia —més clar que un `du` i molt més fosc que un `gc16`— i
  un setzè de brutícia per pintada, o sigui que una caixa que canvia cada minut acaba ensenyant el minut
  deabans. **Fins a la 0.88.18 l'emulador deia el contrari** («netegen sense ensordir la pàgina») i això feia
  gratis, aquí, l'única decisió que el sistema pren a tot arreu: una pàgina que no s'embruta mai.
  La prova que ho separa és `test_a_gld16_leaves_a_trace_and_a_gc16_takes_it_away`.- **El gra**: **cinc de cada mil** píxels d'una pintada de `du` no arriben al nivell que se'ls va demanar
(dotze de cada mil amb `du4`), i **una de cada quatre vegades la fallada és de dos nivells** i no d'un. La qualitat de cada dia
en té **un** de cada mil.
El píxel s'hi queda fins que alguna cosa neteja la zona. És determinista —un hash del lloc i no un
`random`— perquè una pàgina que canvia a cada tirada no es pot provar.
- **I la pintada ocupa el seu temps**: `idle()` no diu que sí fins que el rellotge de l'emulador passa el bus
  de la regió **i** la durada de la qualitat, o sigui que una pàgina sencera a l'emulador dona el número de la placa
  (vegeu el bus, a sota).
- **El color és el del paper i no el d'una pantalla**: el nivell 15 és `#EFEADC` (paper calent), el 0 és
  `#1A1B18` (la tinta més fosca que arriba el pigment) i els catorze del mig són la recta entre els dos.
  El panell no té color i la finestra no n'inventa cap.
- **El parpelleig, en fases i en el seu temps**: els dos terços primers de la pintada són les **blincades**
  de la qualitat —quatre al `gc16`, dues al `gl16` i a l'`a2`, cap al `du`— i l'últim terç és **la imatge
  arribant**, en **dos** trossos visibles que van del nivell de l'última blincada al que va demanar la pintada. Eren sis
  fins a l'11/12, i sis graons alentits són un redibuix que qualsevol mira: a mig metre del vidre el que es veu és el
  parpelleig i la pàgina, i prou.
  `step_ink()` és el que ho mou, i el demanen les dues coses que miren el vidre: `idle()` —una app que
  espera la tinta espera el parpelleig i l'arribada— i la finestra, que per això redibuixa quan canvia el
  comptador de blincades (`ink_steps()`) i no només quan canvia el de pintades. Un parpelleig que no es
  dibuixa no és un parpelleig. **I les qualitats que no parpellegen ho diuen amb el temps**: un `du` no
  canvia la pàgina fins que els seus 120 ms han passat, perquè la tinta no hi és abans. Les blincades i
  els temps són els del full del fabricant i no d'aquesta unitat: a la placa, `a2` es va mesurar com a no
  pintar res (docs/95, E-7), o sigui que aquí l'emulador és més optimista que el vidre que té algú a les mans.
- **El vidre treballa mentre el driver espera** (0.64.0). Una pintada té el seu cridador parat **més d'un
  segon** —el bus de la pàgina sencera, i la tinta— i el panell no s'atura: el controlador continua fent
  les blincades de la regió que li han donat. L'emulador dibuixava la finestra **un cop per torn**, i un torn
  és una pintada, o sigui que s'empassava justament el que la finestra havia d'ensenyar: entre la pàgina
  d'abans i la de després no hi havia cap fotograma (trobat a la finestra, 4/11: una pàgina amb imatges passava de
  la pàgina del shell a la imatge sense un negre). Des d'aquí `MemorySurface::wait_and_pump()` parteix
  cada espera del vidre —el `wait_paint` de la pintada anterior i l'enviament pel bus— en trossos de
  **10 ms** i crida el *pump* de la finestra entre tros i tros, que és `pump_gui` i la mateixa
  `step_ink()` de sempre. Amb una gravació a 25 fotogrames per segon d'una pàgina de text al `--gui`: **dos
  fotogrames negres, dos de blancs, dos de negres, dos de blancs** i després els dos trossos de l'arribada
  —que són els 450 ms del `gc16`—, i la finestra respon al teclat durant tot el temps. El model no canvia
  cap número: només qui mira i quan.

### El bus, que no és la tinta i també es paga (1/11)

Entre l'app i la tinta hi ha el cable. El driver envia **la regió que canvia** al controlador abans de
demanar-li que pinti (`It8951::flush`), i aquell enviament té dos preus: els bytes i les files.

| Peça | Quant costa | D'on surt |
|---|---|---|
| Un byte | **0,8 µs** | el bus del driver, **10 MHz** (`kSpiHz`): quatre bits per píxel, o sigui dos píxels per byte |
| Una fila | **100 µs** | **comptats pel driver** (15/11, docs/95 E-11): amb els microsegons presos al voltant de cada transacció, una pàgina de 540 files de 480 bytes va gastar **282 ms** amb una fila per transacció i **229 ms** en esclats, o sigui que la transacció costa **uns cent microsegons** i no el mil·lisegon que s'havia inferit l'1/11 (una pàgina sencera de text de 1 985 ms menys la tinta i el cable). La inferència era **deu vegades** el que és |

- **La pàgina sencera, amb la barra de 48 files, són 360 ms de bus**: **912 files** de 270 bytes a
  0,8 µs més les 912 transaccions de cent microsegons (la vista d'una app fa 540 × 892 des de la 0.190.287,
  que la franja de baix en pren vint). La barra dels setze
  nivells, 37 ms. Amb la tinta (120 del `du` i 450 del `gc16`), una pàgina sencera de text dona **902 ms al model**.
  **La mesura de l'1/11** —amb la barra de 28 files, 1 970 ms a l'emulador i 1 985 ms a la placa— quadrava amb
  una fila d'1 100 µs perquè la fila era **una inferència**; el 15/11 el driver la va comptar i és de cent
  microsegons, o sigui que aquells dos números eren **falsos de dalt a baix** (docs/95, E-7 i E-11).
- **I el que una pàgina sencera imprimeix a l'emulador és més gran, i amb raó**: **al voltant de 2 840 ms** el 3/11 amb la barra de
  48 files, perquè la **barra del sistema** es repinta amb `gc16` mentre l'app espera la tinta i
  `ui.idle()` de l'app espera també aquella tinta. `stats` en compta **cinc `glass.flush`**: el `du` de
  la pàgina i quatre `gc16` —el de l'escala i els de la barra que es repinta. És el que fa la placa quan
  la barra canvia; a la mesura de l'1/11 la barra no es va moure i per això no hi és.
- **I una pintada espera l'anterior**: un `present` de dues qualitats és **dos pintats**, i el segon no
  envia res fins que el primer ha acabat la tinta (`wait_paint`, docs/50). És el que fa que la pàgina sigui
  la **suma** —1 200 de bus del `du`, 120 de la seva tinta, 157 de bus del `gc16` i 450 de la seva— i no
  una cursa entre dues coses que al vidre van d'una en una.
- **I el bus atura el nucli, com a la placa**: l'emulador fa l'espera dins del `flush` amb `pal::delay_us`
  —`std::this_thread::sleep_for` al PC— i el fil no avança, que és el que passa mentre el bus està
  ocupat. És el mateix criteri que el port sèrie a 115 200 baud i que les lectures del disc: el cost
  s'hi paga, no es desa en un número.
- **I el codi de l'app també costa** (0.29.0): la placa executa cada instrucció de l'intèrpret a
aquests milisegons, i el PC a un gigahertz, o sigui que un bucle que al vidre dura un segon aquí dura
un mil·lisegon. El ganxo de l'intèrpret en compta **dos mil** i en paga el preu 
(`--lua-cpu`, **60 ns** a 160 MHz, dividit per la freqüència simulada) quan la suma passa de mig
mil·lisegon, i el que queda es paga al final del torn; amb això, `lua.own` i `lua.run` de `stats` diuen
a la placa i a l'emulador el mateix ordre de número. És el número del model i no una mesura: es pren a la
placa amb un bucle i la fila `lua.own` (docs/95).
- **I el torn també costa** (0.58.0, 0.60.0): un torn del nucli és **1 ms** a la placa —FreeRTOS, els
controladors i la volta al bucle— i **0,15 ms** al PC, i la diferència es paga **després de cada
torn** (`kTurnOverheadUs` = 850 µs, `--no-delay` la treu). I **un venciment es despatxa al torn
següent**: quan l'espera s'acaba, l'emulador encara paga el torn que la placa triga a reprendre la tasca
(`kDispatchUs` = 1 000 µs), que és el mil·lisegon de més que fa que cent esperes d'1 ms costin 199 ms
a la placa i 115 al PC (docs/75). No es modela la instrucció del Xtensa: es modela el **torn**.
Mesurat el 3/11: 1 000 esperes d'1 ms triguen **2 107 ms** a l'emulador amb el model encès i **1 064 ms**
amb `--no-delay`, contra els **1 990 ms** de la placa: un **+5 %**, que és la resolució del despertar
d'aquest PC i no una decisió.
- **Per això una pàgina a l'emulador es nota**: amb `--gui`, una pintada de pàgina sencera té el cridador quiet
  més d'un segon. No és un defecte de la finestra: és el que fa la placa. I des de la 0.64.0 la finestra
  **no s'hi queda quieta**: el vidre camina la seva tinta durant l'espera i les blincades es veuen.

**`--no-ink`** treu el model i deixa el vidre de sempre: pintada instantània i exacta **i cap enviament**
(un vidre que canvia píxels no té res a enviar). És el que fan servir les proves —que no han de pagar mig
megabyte de buffers, mig segon de tinta ni un segon de bus per pàgina— i és el que queda si algú vol
comparar el dibuix amb el d'abans.

**Quant costen aquests dos buffers**: el model guarda *el que el vidre ensenya* i *la brutícia de cada
píxel*, quatre bits cada un, o sigui **259 200 B per buffer** a la pàgina de fàbrica —**518 400 B els
dos—**. És memòria del PC i no de la placa, però és el motiu pel qual **el model neix apagat a les
proves**: `set_ink(true)` és el que diu una prova que vol mirar la tinta, i la resta no paguen el mig
megabyte ni el mig segon d'una pàgina.

**El que continua sense ser el panell**: la tinta es mou **a fases i no en una corba contínua** —quatre
blincades i dos trossos d'arribada són sis fotogrames, no el pendent real d'un pigment—, el cost d'una fila
és **una mesura des del 15/11** (282 ms contra 229 per a les mateixes 540 files, o sigui cent microsegons per
transacció) però no està descompon·gut: se sap quant costa, no per què costa això, i els
temps de la tinta són els del full del fabricant i no s'han vist en aquesta unitat. Tot el que és model és
en un fitxer (`emu_ink.cpp`), perquè un dia a la placa el canviï (docs/95).

## Els tipus de lletra: un fitxer de text, i res més (1/11, 0.36.0)

El text del sistema tenia una sola lletra —5 × 7, només majúscules, 295 bytes de taula a la flash— i ara
**una cara és una cosa que es pot carregar**: `ui.load_font('/res/fonts/el-que-sigui.lfont')`. El format és
text pla, un glif per bloc i `#` per tinta, o sigui que s'escriu amb qualsevol editor i el sistema no porta
cap descodificador.

```
; un tipus de lletra de lunok, un glif per bloc
lunok-font 1
width 3
height 5
gap 1
char 48
###
#.#
#.#
#.#
###
```

| Directiva | Què diu |
|---|---|
| `lunok-font 1` | La primera cosa del fitxer, una vegada. Una altra versió es refusa |
| `width <1..16>` | Columnes d'un glif. Ha de ser abans del primer `char` |
| `height <1..16>` | Files d'un glif, i les línies que es llegeixen després de cada `char` |
| `gap <0..4>` | Columnes en blanc entre dos glifs |
| `char <codi>` | El codi que dibuixen les `height` línies següents, **en ordre i sense forats** |

- **Un fitxer que no és una cara es refusa amb el motiu**, i el motiu és el que l'app ha d'ensenyar a qui l'ha
  escrit: `not a lunok font`, `width is one to sixteen`, `height is one to sixteen`, `a glyph has fewer
  rows than the face is tall`, `the glyphs of a face come in order`, `a face with no glyph`. Una línia que
  no és cap directiva tampoc s'ignora: una errata en un fitxer és una cara que no funciona i això s'ha de
  dir.
- **Una cara pot ser parcial**: un codi que no hi és és un forat i la línia avança igual, de manera que una
  cara de deu xifres és legal i el text del voltant no es desplaça.
- **El que costa**: `96 × 16 × 2 = 3 072` bytes per cara —des de la 0.55.0 la cel·la és de setze per setze
  amb dos bytes per fila—, demanats a la memòria extra i comptats al pressupost de l'app (docs/75), més el
  text del fitxer mentre es llegeix (el bloc es torna de seguida). La cara torna quan l'app fa
  `font:release()` o quan l'app s'acaba, i un canvas que la feia servir torna a la font del sistema en
  comptes de llegir un bloc que ja no hi és.
- **I una cara es pot fer d'una font de debò**: `tools/ttf_to_lfont.py` converteix un `.ttf` en un `.lfont`
  a una mida triada (Pillow, el glif centrat a la cel·la perquè la taula és d'amplada fixa, el traç opcional)
  i refusa el que no cap a setze; és el que carrega el lector amb la cara que el llibre porta (docs/30). I una app també pot carregar el
  `.ttf` sencer: una pàgina de botons ho fa amb Lato Black a 24 px i el nucli en dibuixa els outlines, que és el
  camí que no té taula de bits (docs/30).
- **I una cara pot portar els accents** (7/11, 0.127.0): `tools/ttf_latin1.py` retalla un `.ttf` a Latin-1 i
  **escriu els glifs que estan fets de peces**, que és la meitat que no es veu. El lector del sistema llegeix
  un glif com una llista de contorns i refusa un glif muntat de trossos, i mitja Europa de les fonts escriuen
  `é` com la `e` i l'accent amb un desplaçament: el fitxer només retallat donava l'amplada bona i **cap tinta**.
  L'eina camina les peces (`DecomposingRecordingPen`) i les torna a escriure com un dibuix (`TTGlyphPen`), i
  treu els hints perquè aquest lector no executa mai cap instrucció d'un glif. Mesurat a la cara del llibre:
  232 glifs, 55 aplanats, el més gran de 85 punts i 5 contorns, **23 856 B**. La mateixa ordre amb `--set ascii`
  fa les cares del sistema tal com són ara, i el que la prova mesura és el cas
  `test_a_latin1_face_draws_the_accented_letters` de `test_font`.
- **I es mira en una pàgina**: la font del sistema i una cara carregada a la mateixa pàgina, amb el que cada cara diu
  de si mateixa i l'amplada d'una línia a la consola, i tots els
  glifs del sistema dins de la seva cel·la, que és el que diu si els bits cauen on toca. Totes dues van amb
  `--display` (o `--gui`) i s'acaben soles.
- **El que no hi és**: ni kerning, ni una taula per sota de `0x20` o per sobre de `0x7F` **en una cara de
  bits**. Una cara de bits és un mapa de bits i un fitxer de text el descriu sencer; una cara d'**outlines**
  (`.ttf`) és l'altre camí, la dibuixa el nucli a la mida que es demana i **porta els codis que porta el
  fitxer** (des de 0.127.0 se li pregunten tots els bytes, no només l'ASCII; docs/30).

## El tàctil: un dit que costa el que costa (1/11)

El vidre de l'emulador tenia ulls i no dits. **El panell és del model** (`Model::touch`): una Paper de l'emulador porta
el seu **GT911** des que arrenca, i el que se simula no és «on és el dit» sinó el xip: en aquesta placa el
que escanya una app és el que hi ha entre el dit i el full de dades
(`lib/hal_emulator/src/emu_gt911.cpp`, docs/50). Amb `--no-touch` **el panell no hi és**: `IPlatform::touch()` respon
`nullptr` i el nucli no té la capacitat `touch` ni el llegeix mai, que és el cas d'una prova que no és sobre el tàctil
—el mateix que una placa sense el xip, i no un xip que calla— (docs/50, docs/85).

| Què | L'emulador | D'on surt |
|---|---|---|
| El marc | **540 × 960**, i és el de la pàgina: un dit a (100, 200) és a (100, 152) de la vista, sota les 48 files de la barra | la configuració d'aquesta unitat, mesurada amb quatre tocs l'1/11 (docs/95, E-6) |
| Els dits | **2**, no els cinc que caben al marc | `0x804C` = 2 a la config 66 d'aquesta unitat |
| La mida del contacte | **28** al primer dit i **30** al segon | els dos números que va donar la placa amb dos dits (docs/95, E-6) |
| Què costa una lectura | **400 µs** sense dit (l'estat i prou: des de 0.174.4 el zero no s'escriu quan el xip no té cap marc), **1 830** amb un i **2 550** amb dos (l'estat, el marc i el zero): a 100 kHz i nou bits per byte. Mesurat a l'emulador amb la lectura de 800 µs d'abans de 0.174.4, `touch.read` donava **935 µs – 1,1 ms**: l'espera és `pal::delay_us` (`std::this_thread::sleep_for` al PC) i el planificador hi afegeix la resta | la física del bus del xip (docs/50) |
| El probe de l'arrencada | **~17 ms**, una vegada: el producte id i els 186 bytes de configuració, i la línia `[I][TOUCH] GT911 at 0x5d, config 66, 540x960, 2 fingers` | el driver de la placa (docs/50) |
| El temps entre mostres | **10 ms** (`--touch-scan`), i una lectura es pot trobar el marc ja pres | el full del fabricant; **la placa encara no ho ha comptat** (docs/95, E-6) |

**El problema de debò, i el motiu de simular-lo**: el xip **escombra sol i dona el marc una vegada**. El
driver se l'emporta amb un zero al registre d'estat, i una lectura que arriba dins de la mateixa finestra
troba **ningú** encara que hi hagi un dit a sobre. Si el que llegeix va més de pressa que el vidre —un
torn de 20 ms contra un xip de 40— la meitat de les lectures diuen que no hi ha ningú, i el que ha de
sobreviure això és el nucli, no l'emulador. `--touch-scan 40` és exactament aquest cas, i
`Gt911Panel::missed()` compta les vegades que el marc ja era pres.

**I el nucli ja no hi cau (0.174.4)**: pregunta el xip **una vegada per escombrat** —el que digui
`ITouch::scan_ms()`, deu mil·lisegons en aquest vidre— i no una vegada per torn, o sigui que un run de
l'emulador amb una app que gira de pressa deixa `missed()` a zero i la fila `touch.read` de `stats` compta
una lectura per escombrat i no una per torn. El comptador segueix tenint sentit: qui pregunti el xip a mà
—una prova, una app de sonda— encara el veu créixer.

- **Els dits són del test, del guió o del ratolí**, com les tecles: `emu::touch_panel()->finger_down(0, 100,
  200)`, `finger_move`, `finger_up`, i amb `--gui` el botó esquerre de la finestra fa el mateix en el píxel
  que assenyala. Un punt fora del marc no és un dit i es refusa; el tercer dit també.
- **Un toc que comença i s'acaba entre dues lectures és encara el marc de l'últim escombrat** (0.83.0): el
  xip escombra sol i **guarda el que hi ha trobat** fins que una lectura se l'emporta, i l'emulador fa el
  mateix. Sense això, el ratolí de la finestra —que deixa anar el botó en el mateix torn en què el va
  prémer— no arribava mai al vidre: **una de cada vuit premudes** a la banqueta, mesurat amb vuit clics de
  90 ms sobre una tecla (docs/90). El toc es lliura **una vegada i prou**: la lectura següent diu que no hi
  ha ningú.
- **`finger_still_down()` diu si el marc és d'un dit que encara hi és** (0.83.0): el nucli el pregunta i, quan
  la resposta és que no, lliura el toc com una premuda **i la seva deixada alhora**. És el que fa que un dit
  que jeu sobre una tecla escrigui una lletra i un dit que toca i se'n va escrigui la seva, sense comptar
  temps ni endevinar res (docs/50, docs/90).
- **Una espera de la cua del nucli es talla a vint mil·lisegons quan hi ha finestra** (0.83.0,
  `pal::set_wait_slice_ms`): el fil d'un PC dorm en un `select` sobre la consola fins al pròxim venciment
  —sis-cents mil·lisegons en una app que espera—, i la finestra només es mira entre esperes, o sigui que
  dos clics podien entrar plegats al panell i sortir-ne com un de sol. La retallada és el doble del període
  d'escombrat del xip i no toca ni el model ni les proves, que la deixen a zero.
- **Una espera que s'acaba sense res és una mirada a la finestra** (0.190.3, `pal::set_pump`): la retallada de dalt fa que
  el nucli torni al seu torn i el seu torn és qui mira la finestra, però n'hi ha esperes que **no tornen al nucli** —la tinta
  d'una pintada, que té el seu propi `set_wait_pump`, i la **pàgina d'una app que s'ha mort**, que espera el seu `Dismiss`
  sense cap temps límit (docs/30)—. Amb la finestra mirant-se només des del torn, aquella pàgina deixava la finestra sense
  respondre al gestor de finestres i el ratolí no arribava mai al vidre: *«es veu l'error al log i després l'emulator es
  penja "program" is not responding»* (l'amo, 18/11). Ara la `pop` d'una cua buida del host fa **una mirada** al que el run
  hagi registrat (`--gui` hi posa la finestra; un run sense finestra i tota la suite no hi posen res), i la pàgina també la
  demana a cada volta. La resposta de la mirada és la segona porta de la pàgina: **qui tanca la finestra vol que el run
  s'acabi**, i el run s'acaba també quan la pàgina espera —el guió d'un `--script` deixa de llegir línies i el bucle d'un
  run sense guió surt—, que si no era un run que només es podia matar.
- **La finestra és del primer moment** (0.174.6): `set_ink`, `gui_open` i el `set_wait_pump` van **abans** de la corba del
  boot i de `kernel::boot`, i per això el panell de la finestra és blanc abans que cap línia del sistema surti, l'splash del
  boot s'hi veu arribar amb el seu parany i la pàgina del launcher ve darrere. El que es va veure durant un temps és el
  contrari: la finestra s'obria amb la pàgina del launcher ja pintada i les vint línies de pintades del boot anaven a un
  buffer que no era a cap pantalla.
- **El que no hi és, i s'ha de saber**: a l'emulador **no hi ha bus**, o sigui que el tàctil no comparteix res
  amb el rellotge, la FRAM ni el SHT30 i no hi ha cap NAK ni cap conflict; el xip de l'emulador contesta
  sempre a la primera, quan a la placa el probe va haver de preguntar a dues adreces (docs/50); i el marc
  que dona és el de fa menys de `--touch-scan` ms i no el d'un escombrat concret.
- **El que la placa ha de dir encara**: la **velocitat de mostra** (comptar marcs amb el dit, docs/95
  E-6) i **el cost d'una lectura**, que a l'emulador és la física del bus i que `stats` ja compta a la fila
  `touch.read` a les dues bandes.

## Els temps de l'emulador, i el commutador que els apaga (1/11)

Un run de l'emulador **paga la mateixa estona que la placa**, perquè una app que aquí va bé i allà va malament
no serveix de res: el disc (**819 µs** per bloc de 4 KB de flash i **45 ms** d'esborrat per cada sector que
s'escriu, 410 µs per sector de targeta, **90 µs per byte** de FRAM), el **port sèrie** (86,8 µs per byte
a 115 200), la **tinta** (0,8 µs per byte i 100 µs per fila, i la qualitat de cada pintada) i el
**tàctil** (400 µs per lectura sense dit, 1 830 amb un i 2 550 amb dos, i una lectura per escombrat des de 0.174.4). **Tot és un sol
commutador** (`Options::delays`), perquè un run o paga el temps del maquinari o és una prova, i qui en
paga la meitat no mesura res:

| Com s'engega | Els temps | Per a què |
|---|---|---|
| **el binari, per defecte** | **es paguen** | mirar què costa una placa: una pàgina sencera diu **al voltant de 2 840 ms** de pintada (3/11, barra de 48 files) |
| **`--gui`** | **es paguen, i és obligatori** | una finestra és per veure què costa una placa; `--gui --no-delay` es refusa sempre i `--gui --no-ink` quan hi ha vidre, amb una línia que diu per què |
| **`--no-delay`** | **cap espera** | un guió o una mesura que no sigui de temps: la mateixa pàgina sencera dona **11 ms**, que és el sondeig de 10 ms de l'app i res del maquinari |
| **les proves** | **cap espera** (el camp neix fals) | cap suite paga el rellotge; la que mesura temps (`test_ui`, `test_touch`) el posa a cert |

**El model no canvia amb el commutador**: el fantasma d'un `du`, la brutícia, la mida del contacte i el
marc que es dona una vegada hi són igual. El que s'estalvia és el rellotge i no el model, que és
exactament el que vol una prova de píxels.

## El son: un xip que s'atura i unes interrupcions que el tornen (0.190.66)

L'amo: *«L'emulador ha de poder simular LightSleep i DeepSleep de l'esp32 per poder provar l'rtc o els gpio dels botons
físics o el panell táctil enviant interrupcions al SoC adormit»*. Fins a la 0.190.65 una baixada **no dormia**: `FakePower::sleep`
movia el rellotge fins a l'hora i tornava, o sigui que el nucli seguia fent voltes i el que es provava era el camí del despert i no
el son.

Amb els temps del maquinari engegats (el binari i `--gui`; **no** amb `--no-delay` ni a la suite) el xip **s'atura de debò**:

| | què passa |
|---|---|
| **el nucli** | no fa cap volta: `FakePower::sleep` no torna fins que hi ha un motiu, i el bucle, les alarmes i l'app queden aturats com en un xip aturat |
| **el rellotge de la placa** | segueix comptant (i amb `--time-scale` compta més de pressa, o sigui que deu minuts de son es poden mirar en deu segons) |
| **la finestra** | es continua bombejant (`gui_pump`), perquè una finestra que no respon no és una finestra on es pugui prémer res |

**Les portes són les del maquinari**, i totes quatre es poden provar des de la finestra:

- **el temporitzador del RTC**: el rellotge de la placa arriba a l'hora que se li va donar → `WakeBy::kTimer` (i `kClock` si el model té xip de rellotge i la baixada és fonda, que és el corrent que se'n va);
- **una tecla** (`ext0`, el GPIO38 de la Paper): un clic a un botó de la finestra, o `press_key` → `kKey`, i el nucli ho veu com `WakeCause::kOther`;
- **el panell tàctil** (`ext1`, la línia del GT911): un dit a la finestra → `kGlass` (`WakeCause::kTouch`), **només si el commutador del dit és encès** —que és la regla de la placa—;
- **el corrent que torna abans d'hora** (`--wake-early`) → `kSupply`, que és el que la placa diu quan el cable s'ha mogut.

Un run **sense finestra i sense hora** no espera ningú: no hi ha manera de prémer res, i l'emulador ho diu (`kNothing`) en lloc de
penjar el procés. I el que se sent a la línia de l'emulador és:

```
power: deep sleep until 1795170172654 (the chip stops; the hour, a key or the glass wakes it)
power: awake after 1823 turn(s) asleep, woken by a key of the board
```

`sleep_turns()` és el número de voltes d'un mil·lisegon que ha costat el son, i és el que diu si allò ha dormit quan no hi ha
finestra per mirar-s'ho.

**I la becaina del sistema també es modela** (0.190.63): amb els temps engegats, `can_nap()` diu que sí i `nap(max_ms)` atura el
xip aquells mil·lisegons amb les mateixes portes —una tecla, el vidre o el temporitzador—, o sigui que el commutador *Light sleep
instead of wait* de la pestanya Battery es pot veure funcionar en un PC. Amb `--no-delay` la resposta és la de sempre (no s'hi pot
dormir, perquè el rellotge no passa) i el sistema espera despert com abans (docs/50, docs/60, docs/95).
**I aquest banc va pel camí de la becaina demanada** (0.190.178): el son automàtic del xip és cosa d'`esp_pm`, que aquí no hi és, i la
placa diu que no a `open_the_nap_doors`; el que fa `power::open_the_sleep` és demanar la becaina a `nap()` i tornar zero, o sigui que el
torn espera exactament com abans i els comptadors de la becaina es mouen igual. El pany que obre la dormida automàtica només es prova en
una placa de debò (docs/50, docs/85).

### Un son profund és un reinici del xip, i l'emulador el fa (0.190.68)

A una placa un son profund **no torna**: el xip es reinicia i el que ve després és un `kernel::boot` sencer, que llegeix la marca
del son, l'hora i la sessió desada i torna a obrir la pàgina de la persona on era. A l'emulador el procés no es pot reiniciar, i
fins a la 0.190.67 el que passava és que el nucli **seguia** després de la baixada: el run d'abans d'un son profund continuava viu,
la marca del son no es tornava a llegir mai i la sessió no es restaurava. Ara el model ho diu i el `boot` es fa:

- `FakePower::sleep` marca el reinici (`IPower::take_the_restart`) quan el son ha estat **profund** i el run paga els temps del
  maquinari; amb el model de salt (`--no-delay`, la suite) no el marca mai, perquè allà el nucli ha de poder seguir el seu camí i una
  prova de deu minuts no pot costar un boot;
- `power::sleep` **no fa el camí de tornada** —ni mesura, ni diu el despert, ni toca el pany— i el torn del nucli s'acaba a
  `kernel::poll`, que és el que faria el xip aturant-se;
- i el `kernel::boot` el fa **qui porta l'executable** (`main_host`), que és el lloc que fa de xip: quan mira el flag, paga el
  temps del boot (`boot_us`, la imatge de la flash i la prova de la PSRAM, el mateix que la primera arrencada) i arrenca el sistema
  una altra vegada. La pàgina de la persona torna, perquè el que hi ha al disc és el que la baixada hi va deixar (docs/60, docs/75).

**I el motiu de l'arrencada també és del model** (0.190.68): `EmulatorPlatform::reset_cause()` contesta `emu::the_reset()`, que és
`kPowerOn` al primer arrencament i `kDeepSleep` després d'un son profund modelat —el que contestaria l'ESP32—, i `the_reset()` és
també el que permet provar la cruïlla de pistes de docs/60 (una marca de son que hi és, una que s'ha perdut) sense maquinari.

**I el comptador monòton torna a zero amb aquest reinici**, com `esp_timer` a la placa: si seguís comptant, la deriva que es mesura
d'un son profund seria tota l'estona que el procés ha viscut. L'hora no es mou (l'origen es desplaça i la base es recomposa), o sigui
que el run no fa cap salt enrere. El que **no** es buida és el llibre de la memòria del PC: el xip esborraria la RAM i aquí el que hi
ha és un procés que segueix, o sigui que un run amb molts sons profunds ensenya un `mem` que no ha tornat a zero —una diferència de
fidelitat i no un defecte del sistema— (docs/75, docs/85).

## El disc: cada dispositiu amb el seu temps (1/11)

Un sol mil·lisegon per lectura era el número de l'emulador per a tot, i no és el d'enlloc: el disc del Paper
són **tres aparells diferents** i un no s'assembla a l'altre (`emu/disk.h`, docs/50).

| Dispositiu | Unitat | Llegir-ne una | Escriure-la | D'on surt |
|---|---|---|---|---|
| la **flash** (littlefs) | **4 KB** | **819 µs** de cable + 60 de comanda | **6 400 µs** de programa + **45 000 µs** d'esborrar el sector | SPI nor a **40 MHz**, pàgines de 256 B a 0,4 ms i sectors de 45 ms, els números del fabricant |
| la **targeta** (FATFS) | **512 B** | **410 µs** + 200 de comanda | 1 500 µs | el bus de la targeta a **10 MHz** (docs/50) i el temps propi de la targeta |
| la **FRAM** (FM24C02) | **1 byte** | **90 µs** | 90 µs, sense espera | I2C a **100 kHz**, nou bits per byte |
| la **NVS** | una partició de la flash | el de la flash | el de la flash | és la mateixa flash (docs/70) |
| la **RTC RAM** | — | res | res | és RAM del xip, i cobrar-la seria inventar-se un xip |

- **Per què una escriptura és tan cara**: littlefs **no escriu a sobre** del que hi ha. Desar un fitxer
  petit pren un bloc nou, i un bloc nou vol dir **esborrar el sector sencer abans** —45 ms—. És el que fa
  que desar sigui una cosa que es pensa dues vegades, i a l'emulador es paga igual.
- **La PSRAM paga el que es pot pagar**: el bloc que el nucli demana costa el **recorregut de
  l'assignador (20 µs)**. Els bytes no es cobren: llegir i escriure PSRAM és un fallo de cau i un bus,
  que és temps de CPU, i aquest emulador no té rellotge de CPU. On la PSRAM sí que es paga és al bus del
  panell, perquè cada fila que s'envia es copia de la PSRAM (docs/85).
- **`--read-delay` ja no hi és**: era el rellotge pla que s'ha arreglat. El que fa anar de pressa és
  `--no-delay`, que apaga el disc sencer amb la resta.
- **El que la placa pot confirmar**: la fila `flash.read` i `flash.write` de `stats` a les dues bandes;
  el que hi ha aquí és la física de cada aparell i no una mesura d'aquesta unitat.

## La bateria: la d'on tu, al cos de la placa (1/11)

El Paper porta **una cel·la de 1150 mAh a 3,7 V** i la llegeix com a mil·livolts darrere d'un divisor a
**GPIO35** (×2), amb quatre conversions de l'ADC; el portàtil on corre l'emulador porta el que porti i el nucli
en diu un **percentatge**. El que es presta és **el percentatge i no la tensió**, i es presta **sol** (un
model amb indicador el llegeix a l'arrencada; `--battery-host` només ho demana en veu alta): 63 %
d'aquí són 63 % d'allà, i la corba de `hal/battery.h` —la mateixa que fa servir la placa— diu que això és
**3 847 mV**. Una bateria de tres cel·les prestada literalment donaria 11 V, i cap placa d'aquesta família
llegeix 11 V.

- **Es llegeix del nucli, i només quan el nucli és Linux**: `/sys/class/power_supply/*/capacity` i
  `/status`, el primer aparell de la llista que sigui una bateria i tingui percentatge. Un `150` o un `0`
  no és cap bateria i l'emulador no se'l creu; i si la màquina no en té cap —o el sistema és macOS o
  Windows, on aquest camí no existeix—, la cel·la del model comença al **seu càrrec nominal (3 700 mV,
  42 %)**, que és el que una Paper amb una cel·la de fàbrica diria —no `nil`, perquè una Paper no té
  aquest estat.
- **El cable es diu però no es diu a l'app**: `status` diu si la màquina està carregant, i l'emulador ho
  escriu a la línia d'engegada; `power.battery().charging` segueix essent **fals**, perquè el Paper no té
  cap pin per preguntar-ho i una app no ha de rebre una cosa que la placa no sap (docs/30, docs/50).
- **I el rellotge es paga**: quatre conversions d'ADC a ~100 µs i la caracterització del canal la primera
  vegada (~1 ms), o sigui **400 µs per lectura** amb els temps engegats. Amb `--no-delay`, res.
- **L'opció explícita no hi és per comoditat**: el préstec ve sol, però `--battery-mv` mana i una prova no
  en depèn (una prova construeix les seves opcions i no llegeix mai aquesta màquina).

**I el que compta els coulombs ho diu el model i no el fet de tenir bateria** (0.192.35, l'amo: *«ha de suportar el mateix que el hardware
real! (i també emular les limitacions)»*). `battery_detail` i `charger_detail` són coses que només sap un **BQ27220** i un **BQ25896**, i
el divisor del Paper no les pot contestar —el seu HAL deixa les dues al «no» de la interfície—. L'emulador les contestava a qualsevol model
amb `gauge`, o sigui que el Paper de mentida deia mAh, corrent i un carregador que la placa no té, i fins i tot encenia la marca del port
amb `--charging` quan el paràgraf de dalt diu que `charging` és sempre fals en aquesta placa. Ara el model té dues preguntes més
(`counts_the_charge` i el `charger` que ja hi era) i la resposta és la de la placa. **I el mateix amb l'FM24C02**: `/fram` només existeix al
Paper, i l'emulador el donava a tothom; un ATOM i una T5S3 emulats ja contesten `no such directory` com la caixa (docs/50, docs/70).
- **Es llegeix una vegada, a l'arrencada**: el percentatge del portàtil no va baixant dins de l'emulador,
  perquè l'emulador no dibuixa el consum de la placa —té una fila pròpia a la taula de fidelitat— i una
  bateria que baixa sola seria un número inventat.

## El rellotge: cada model diu si escala (0.190.227)

`emu::Model` porta ara `dfs`, i és el que respon `IPower::scales_the_clock` quan l'emulador fa aquella placa: **fals** als dos ATOM —que van
sempre a 240, com a la placa de debò— i **cert** al Paper i al T-Koala. És el que fa que el mateix binari pugui provar les dues bandes: el cas
`test_a_board_without_dfs_runs_at_the_top_and_the_paper_still_scales` arrenca com a ATOM, comprova que el commutador no mou res i que un pas més
baix es refusa, i després arrenca com a Paper i troba el DFS de sempre (docs/50, docs/60).

## El Bluetooth: un ràdio de mentida que ho diu (0.190.200)

L'amo: *«així podrem medir tot en detall i fer l'emulador més realista»*. El ràdio era l'única cosa del sistema que aquesta banda no
podia ensenyar: `bt` deia que aquella placa no en tenia i les cinc files de `stats` del ràdio —`radio.up`, `radio.scan`, `radio.pair`,
`radio.tap` i el `app.start` que les acompanya— no es podien mirar enlloc sense la placa a la mà. Ara hi és, i el que se n'ha fet és el
que un ràdio fa:

```
$ xvfb-run -a ./.pio/build/emulator/program --board m5stack-atom --no-gui --script guio.txt
lunok> bt host scan 2
bluetooth: listening for 2 second(s)...
  0  Teclat de la casa        C0:FF:EE:00:00:01   -58 dBm  keyboard
     appearance 0x03C1, service 0x1812, and it announces HID
  1  Ratolí de la tauleta    C0:FF:EE:00:00:02   -71 dBm  mouse
     appearance 0x03C2, service 0x1812, and it announces HID
bluetooth: bt host pair <n> takes one of them
lunok> bt host pair 0
bluetooth: pairing...
```

- **Qui decideix si hi ha ràdio és el build del model, i no una opció**: `Model::bt` és cert a l'ATOM —i al Matrix, que és el mateix
  firmware—, a la Paper i a la T5S3, perquè els seus `sdkconfig.defaults` demanen NimBLE, i fals al T-Koala i al devkit. Un emulador
  d'una placa sense ràdio amb ràdio seria una placa que no es ven, que és la mateixa regla que fa que un `--display` a un ATOM es
  refusi (docs/50).
- **Els aparells són una taula d'aquest binari**: un de cada cosa que un anunci pot dir —un teclat amb el servei HID, un ratolí, un
  telèfon, una televisió que es diu com les del saló i un que no diu com es diu—, amb el senyal de cadascun. **Les adreces són totes
  `C0:FF:EE:…`**: una mentida que es confon amb el maquinari és pitjor que no tenir-ne cap, i el registre diu que el ràdio és un model.
- **L'exploració costa el que costa a la placa**: amb els temps engegats, `bt host scan 2` s'hi està dos segons i la fila `radio.scan`
  ho diu; amb `--no-delay`, res.
- **Un teclat que escriu de debò, i pel camí de sempre**: `--bt-type hola` fa que el teclat de l'altre cap enviï els vuit bytes d'un
  report de boot, una tecla cada cop, quan el vincle es fa —`host_sink` és `kernel::bt::keys_arrived` i d'allà va a `shell::feed`, o
  sigui que el que es prova és el report i no una frase escrita al prompt—. **El retorn de línia no s'hi fingeix**: una tecla que
  executés una comanda des de dins d'una altra tornaria a entrar al shell, i això no és el que es vol mirar aquí.
- **El que no fa**: no té pila de debò, no lliga res amb ningú de fora i no recorda els vincles entre dues execucions —`host_reconnect`
  contesta que no fins que quelcom s'ha lligat en aquest mateix run—. Les proves del camí del report i de la llista de l'scan són aquí;
  les del maquinari segueixen demanant un teclat a la mà.

## El LoRa: un aire inventat que es declara (0.192.49)

El model de la T5S3 diu que porta un SX1262 (`Model::lora`) i `lib/hal_emulator/src/emu_lora.cpp` li dona **un aire
que aquest fitxer s'inventa i que la documentació diu**: no hi ha cap xip a l'altre costat de res, i el que hi ha és el
que fa falta perquè una pàgina d'escombrat es pugui mirar sense una placa a la mà.

- **Tres nodes de LoRa a la banda de 868**: 868,1 MHz amb SF9 i −67 dBm, 868,3 amb SF7 i −104 dBm, i 868,5 amb SF12 i
  −88 dBm. Cada un dona un paquet cada dos, dos i mig i tres segons amb el seu text (`n1 temp 21.4 hum 48`, `n2 batt
  87%…`, `n3 counter 4172`), i **un de cada vuit arriba amb el CRC malament**, perquè una pàgina que ensenya el CRC
  també es pugui provar amb una pèrdua.
- **Una portadora contínua a 433,92 MHz** que no dona cap paquet: és el que un monitor ha de saber distingir d'una
  senyal, i el que fa que `apps/lora` no sigui un llistat de números bonics.
- **Un terra de soroll que es mou** al voltant de −121 dBm, i **l'amplada de banda del receptor mana**: el que cau fora
  del canal que s'escolta no compta, o sigui que un escombrat de 100 kHz de pas veu els tres pics i un de 200 no en veu cap.
- **El que no fa**: no transmet res (la interfície no té cap porta per fer-ho), no simula el fil del SPI i el seu
  rellotge és el del run.

## El rentat entre dues apps: el sistema mira què ha ensenyat la pàgina (1/11, 0.37.0)

Quan una app marxa, la vista es posa blanca i **el vidre s'ha de quedar net**, i el que costa netejar-lo no és
el mateix per a totes les pàgines: una pàgina de text no necessita el mateix rentat que una fotografia. El
sistema ho compta sol, i no ho pregunta a l'app, perquè **cap app sap què hi havia abans**.

- **Què compta**: `ui::levels_shown()` és un bit per cada nivell dels setze que la pàgina ha ensenyat des de
  l'últim rentat (es marca a `put_pixel` i a `put_rect`, que és on acaben totes les primitives i el text), i
  `ui::paints_since_clean()` compta les caixes de píxels que s'hi han posat.
- **Què decideix** (`ui::cleaner_for`, amb prova a `test_ui`):

| La pàgina ha ensenyat | Rentat | Per què |
|---|---|---|
| res | `du` | no hi ha res a netejar, i el més barat és el que no fa res |
| només els nivells 0 i 15 | **`a2`** | és el rentat de dos nivells: 290 ms en comptes de 450 |
| quatre grisos o menys | `gl16` | setze nivells sense el flaix negre |
| una fotografia (molts nivells) | `gc16` | només el rentat complet deixa el paper net |
| **32 pintades ràpides o més** | `gc16` | passat aquest número el que es veu és el fantasma de les pintades, sigui quina sigui la pàgina |

- **I qui paga**: el rentat es demana a `ui::attach()`, quan la vista passa a l'app següent, i **no s'espera**:
  la primera pintada de l'app que ve s'encua darrere. El número `32` és una constant dita en un sol lloc
  (`kManyPaints`, `ui.cpp`) perquè algú la compti a la placa i la canviï (docs/50).
- **Què es veu a l'emulador**: `docs/85` ja sap com costa cada qualitat; el que això afegeix és que el canvi d'app
  costa 290 ms i no 450 quan l'app era de text, i que una app que no hagi pintat res no costa res.

## El terminal no es pregunta (i des de la 0.190.187 no s'hi escriu res)

La línia del prompt es redibuixa a cada tecla amb **espais i retrocessos**: el mateix dibuix amb els codis que
qualsevol port entén, i cap `ESC [ K` ni `ESC [ n D`.

Hi havia hagut una detecció —la consulta *Device Attributes*, `ESC [ c`, amb 400 ms d'espera i fins a tres
preguntes— i una paleta de colors que en depenia, i les dues van marxar a la **0.190.92** (l'amo: *«esborra la
comanda "ansi" i treu els textos ANSI del codi»*). El parser que les llegia, `shell::ansi_reply`, s'hi va quedar
orfe fins a la **0.190.187**, que el va treure amb la resta de codis: el `clear` del prompt, les sis funcions de
`term` de Lua i la capacitat `ansi`, que deia que el terminal entén els colors i era l'invitació a escriure'ls.
**El que queda de codi amb un `0x1b` és llegir tecles**, que no és el mateix que escriure-les: una fletxa és
`ESC [ A` i una tecla premuda arriba així (docs/30).

### I l'emulador no té el terminal del cable (0.190.222)

El terminal de debò —`linenoise`, el cursor, l'historial, el tabulador— **viu a la banda del cable** i no aquí. L'emulador diu que no a
`IConsole::has_a_line_editor` i es queda amb el camí de bytes de sempre: el prompt es redibuixa amb espais i retrocessos i **no s'hi escriu
cap `ESC [`**. No és una excepció, és la resposta per omissió de la porta: una banda que no vol editor no ha de fer res (docs/50). I això és
el que fa que aquesta casa es pugui provar sense cap placa.

**Qui provi el terminal al cable ha de saber dues coses del monitor**:

- **`pio device monitor` no és un terminal**: porta un filtre que envia la línia sencera quan es prem Enter (`send_on_enter`) —amb ell les
  fletxes no arriben al terminal i no hi ha manera de moure el cursor; `--filter direct` les hi envia— i, sobretot, **no contesta cap
  pregunta de terminal**. Com que `linenoise` mesura el prompt i l'amplada preguntant-ho (`␛[6n`), la sonda del principi falla i **el que
  queda és l'editor propi del shell**, amb espais i retrocessos, exactament com a l'emulador. No és cap avaria: és el monitor que no és un
  terminal.
- **I si la placa va arrencar abans que el monitor fos obert, hi ha la comanda `terminal`** (0.190.230): la sonda es fa un sol cop, al segon
  d'arrencar, o sigui que gravar amb `pio run -t upload` i obrir el monitor després deixava la sessió sense cursor ni colors fins al proper
  reinici. `terminal` al prompt torna a preguntar-ho amb el monitor ja escoltant i, si contesta, encén l'editor i el color de la sessió; si no,
  diu que el monitor no és un terminal i el shell es queda amb el seu editor de text pla (docs/30, docs/50).
- **Dins del VS Code els colors hi surten, si el monitor no els toca**: el terminal integrat és xterm.js i entén la paleta de 256; el que
  decideix és `monitor_filters = direct` a `platformio.ini` (cap filtre pel mig i les tecles a la primera premuda) i que el terminal contesti
  la sonda. **La línia que ho diu és del registre**: `[I][CONSOLE] the terminal is up and speaks ANSI (cursor, colour, history) on 120
  column(s)`; si aquesta línia no hi és i en surt una de `does not answer escape codes`, el que falla és el monitor, no el color.
- **Per veure el cursor i els colors, cal un terminal de debò**: `tio`, `minicom`, `screen` o l'editor que sigui, que contesti la sonda.
  Amb un d'aquests, el prompt surt amb el seu color, les fletxes mouen el cursor i el tabulador completa. **I la resposta de la sonda és una
  dada que el nucli llegeix** (`IConsole::speaks_ansi`, 0.190.223): diu si el que hi ha a l'altre cap entén els codis, i és el que decideix si
  el prompt porta color i si `clear` neteja la pantalla o fa pujar quaranta línies. L'emulador contesta que no, i per això aquesta casa es pot
  provar sense cap placa (docs/30, docs/50).

I **el que no s'hi pot escriure**: la línia del terminal passa per `sanitize()`, que treu el que no és `isprint` en el joc de caràcters C, o
sigui que **una lletra accentuada no arriba** al shell pel cable. A l'emulador i a la consola del vidre no es perd res, perquè per allà no
hi passa (docs/30, docs/50).

### La placa que es queda clavada amb `pal_line` (0.190.225)

L'amo ho va veure a la placa: escriure una lletra i que la consola no torni, amb això al registre:

```
lunok> m
E task_wdt: Task watchdog got triggered. The following tasks/users did not reset the watchdog in time:
E task_wdt:  - IDLE (CPU 1)
E task_wdt: CPU 1: pal_line
```

És la tasca de l'editor menjant-se el processador: el segon nucli no arriba ni a l'`IDLE`, o sigui que no és una espera, és un **bucle**. I el
bucle és dins de `refreshMultiLine`, que treballa amb **l'amplada que li ha contestat el terminal** i amb l'estat de l'editor, que viu a la
pila de la tasca: una amplada de zero hi divideix (i la rutina de divisió d'aquest xip dona voltes per sempre) i una pila plena fa que
l'amplada sigui el que hi hagi. Per això la 0.190.225 porta **vuit kilobytes de pila** en lloc de quatre, **pregunta l'amplada abans**
d'encendre l'editor (i se'n queda fora si no és d'un terminal de debò), i **diu al registre quants bytes de pila queden** després de la
primera línia. I el fil de la consola torna al **sondeig** d'un mil·lisegon, amb la interrupció guardada al codi (docs/30, docs/50, docs/75).

### Quan la placa ensenya `␛[5n` en arrencar (0.190.224)

Li va passar a l'amo: *«I el suport per ansi ? no veig color enlloc»*, amb això a la pantalla:

```
type 'help' and Enter.
␛[5n
the session is closed: press Enter to open one
```

**No és cap avaria, és la resposta que no hi és.** `␛[5n` és la sonda —la pregunta *Device Status Report*— i el monitor l'ha **escrita** en
comptes de contestar-la. Un monitor així no és un terminal: si no entén aquest codi tampoc no entendria els del color, o sigui que no hi
hauria colors ni amb la sonda a favor. El sistema fa el que ha de fer: `speaks_ansi` diu que no i el shell escriu text pla.

- **La pregunta es renta**: quan ningú no contesta, el que hi ha a la pantalla es tapa amb un retorn de carro i vuit espais, i en un
  terminal de debò no es veu res (ni la sonda ni el rentat).
- **El registre diu què cal**: `[W][CONSOLE] the other end of the cable does not answer escape codes (no terminal) … a terminal of truth
  answers -- tio, screen, minicom, or \`pio device monitor --filter direct\``. Amb això, el prompt surt amb el seu color, les fletxes mouen
  el cursor i el tabulador completa.
- **I no hi ha cap interruptor per forçar-ho**: `linenoise` mesura l'amplada i el prompt preguntant-ho (`␛[6n`) i, si ningú no contesta,
  **es menja les tecles** fins que en surt una `R`. Un «sí, tinc terminal» forçat en un monitor que no ho és deixaria el teclat pitjor que
  abans; el que cal allà és text pla, que és el que hi ha (docs/30, docs/50).
## Què mirar, i amb quina app (1/11)

**A l'emulador, el maquinari del model hi és des de l'arrencada**: el vidre i el GT911 d'una Paper són allà sense cap bandera (i `--no-display` / `--no-touch` els treuen), o sigui que una app que dibuixa amb el dit va amb `--board m5stack-paper` i prou. **I amb `--gui` el dit és el ratolí**: es prem i s'arrossega damunt de la finestra. El que no hi és mai és el que el model no té: un `--display` a un ATOM es refusa dient que aquella placa no té pantalla.

**`cat` imprimeix el fitxer sencer** des de la 0.82.2 (abans s'aturava als primers 1 024 B sense dir-ho) i
`hexdump` el llegia sencer des de sempre: el que triga una pàgina gran és el **cable** —1,3 MB a 115 200
baudes són uns dos minuts— i no un sostre amagat. A l'emulador, `cat /sd/http/watch` amb una targeta de debò
(`--sd emulator/sd`) treu els 1 327 963 B i l'última línia hi és; `hexdump /sd/http/apps` dona 2 783 files i
l'última comença a `0000ade0`, que és l'últim tros de 16 B del fitxer (docs/30, docs/70).

**El que va fer falta perquè els editors obrissin un fitxer de debò**: un bloc de la PSRAM que no podia créixer
on era es movia només a l'altra memòria, i si el veí estava ocupat l'emulador deia `not enough memory` amb quatre
megabytes lliures (docs/75, la secció del heap de l'emulador). Ara pot anar a qualsevol taca de la seva.

**Les onze apps del disc són les que es veuen a l'emulador i al vidre, i són les mateixes**: el que es veu a
un costat i a l'altre és la mateixa pàgina, i els números s'hi poden comparar. **I totes onze porten icona** (0.170.1,
la norma de docs/40): la graella dibuixa el PNG de cada app, i la lletra en una caixa que es veu un instant mentre
arriba la imatge no és la icona de ningú. Les apps de demostració que
provaven cada control una per una ja no hi són —el que queda és el que una persona fa servir— i el que
provava cadascuna ho diuen les taules de docs/50 i docs/92.

| App | Què prova | Què mirar |
|---|---|---|
| **`run home_eink`** | **el launcher** (0.153.0): la graella de les apps del disc, amb la pàgina que arriba abans que les imatges, **el paginador de punts del sistema al peu** (0.175.0) i les pàgines que es passen **amb un dit que camina de costat** o amb el dial | que la primera pàgina surt de seguida amb el nom de cada app i una imatge genèrica, que les imatges arriben una a una, que un dit sobre una imatge arrenca aquella app, que **un dit cap a l'esquerra passa a la pàgina següent i cap a la dreta torna enrere** (i que el peu ho diu amb els punts, no amb un `N / M`), que el gest **no arrenca res** i que el launcher torna quan l'app marxa |
| **`run calculator`** | **la calculadora** (0.121.0): el teclat de dinou tecles pintat a mà, els signes de l'original i una línia de resultat | que les tecles són on han de ser i que un número i una operació donen el que donaven a l'original |
| **`run editor [path]`** | **l'editor gràfic** (0.87.0): una pàgina que s'escriu amb el teclat del sistema i que es comanda amb la **barra de menús del sistema** —**File** obre, desa, desa com i tanca, i **View** porta `Read Only` i `Word wrap` amb una casella dins del menú—, amb el camí en una targeta | que el menú es plega sol i no deixa la targeta pintada al paper, que `Read Only` amaga el teclat i la pàgina creix, que `Word wrap` mou les files, que **un fitxer llarg porta la barra de desplaçament al cantó dret i el swipe la mou** i que desar **escriu el fitxer de debò** |
| **`run reader [path]`** | **el lector d'EPUB** (0.120.0 i enllà): el zip del llibre, l'HTML de cada capítol i la pàgina composta amb la cara i les imatges que el llibre porta | que un llibre de debò s'obre sencer i es pot fullejar, que les imatges hi són, que **la pinça de gran a petit el tanca** i que la pàgina dura el que dura un canvi de pàgina i no mitja hora |
| **`run shell`** | **el terminal al vidre** (0.163.0): el prompt del sistema amb pestanyes que es tanquen i la cara petita fixa | que una ordre s'escriu i respon a la pàgina, que les pestanyes es tanquen i que **sortir d'un app torna a la vista de sota abans de tancar** |
| **`run timeclock`** | **el rellotge de fitxar** (0.125.0): tres tecles, el dia a sota i la setmana darrere d'un ull | que les tres tecles obren, tanquen i aturen el dia, que la llista de marques creix i que la setmana es dibuixa |
| **`run wipe`** | **l'esborrador** (0.171.0, i la porta de la flash des de la 0.171.1): la pàgina que buida el **magatzem de claus**, **la targeta** i **la flash del sistema**, les tres portes amb una targeta d'avís que la persona ha de respondre que sí —i el dial comença a la porta segura—, la barra que diu «encara no ho sé» mentre la crida treballa i el 100 quan la resposta arriba, i la targeta final que ofereix reiniciar amb `sys.reboot` | que la targeta de l'avís es dibuixa **sencera** (títol, cinc línies de missatge i el peu), que sense targeta al sòl el botó de l'SD surt fluix i el dial el passa de llarg, que un `run wipe boxes` dona les tres caixes i quin dels tres portells és obert, i que **res no s'escriu abans de l'accept**: després, el log diu `wipe: nvs erased N` o `wipe: lfs erased N` i el volum és buit (docs/30, docs/70) |
| **`run fonts`** | **el visor de les cares** (0.174.1): la lleixa de tot el que hi ha a `/fonts` —les cares del disc, les de la targeta i, si l'app en porta, les seves— amb el format i els bytes de cada fitxer, i la pàgina d'una cara amb el seu nom, el que el nucli n'ha fet i les mateixes paraules dibuixades amb les seves lletres a les mides que li toquen | que els quatre lectors del nucli surten amb el seu nom —`BDF`, `PCF`, `lunokOS` i `TrueType`— i que **un fitxer que no és una cara no és una fila**: el motiu el diu la consola (`fonts: LICENCE.txt none 8 147 not a face`) i la pàgina compta els que ha deixat fora, que un dit en una fila obre la cara i el dibuixa amb ella mateixa, que `run fonts shelf` dona el lloc de cada fila, que **una pàgina de la lleixa es passa amb un dit cap a l'esquerra o cap amunt** (0.179.51, `fonts: page 2`) i que la tornada és el botó i el pessic (`fonts: back`) |
| **`run tz`** | **l'hora de la persona en un mapa del món** (0.170.0): el mapa de 500 x 250 amb les zones marcades com una gràfica —una banda a dalt i una a baix amb una línia a cada hora—, la frase `Selected timezone: +01:00` que un toc actualitza, el botó de l'NTP, la casella de l'**horari d'estiu** (0.179.50, que suma una hora a la zona) i el desplegable del primer dia de la setmana | que el toc en una banda diu l'hora que és i **no la desa** (es desa en tancar, i el log diu `tz: saved +04:00` amb l'estiu encès), que la casella de l'estiu mou la banda i la frase i que el desplegable canvia el calendari del sistema a l'acte (`cfg week` ho diu), i que `run tz zones` dona el mapa, el lloc de cada hora i el de cada control perquè una prova hi posi el dit (docs/30, docs/60) |
| **`run luaperf`** | **el preu d'una instrucció de Lua** (0.169.3): un bucle de tres instruccions comptades al bytecode, el mínim de tres tirades amb el vidre quiet i mitja segona de voltes per dir què val una tanda de les instruccions que val un torn —les que digui `sys.turn()`, 20 000 de sèrie des de la 0.174.7— contra els 120 ms d'una pàgina de tinta i contra els 10 ms que una mà no nota | que les dues llargades donen els ns per volta que diu el model (66 ns per instrucció aquí, que són 60 de model i el torn de 850 µs a dins), que la pàgina diu el mateix que la consola i que el número és el que decideix si el pressupost es retalla o no (docs/95, E-9) |
| **`cfg keyboard`** | **els teclats** (0.93.0): `cfg keyboard` en dona la llista —`qwerty`, `azerty` i `serial`— i `cfg keyboard azerty` en tria un, el desa a l'NVS (`cfg/keyboard`) i l'arrencada el torna a posar; `cfg` mostra el que hi ha amb la resta d'ajustos | que la primera tecla de la fila de dalt és una `q` amb qwerty i una `a` amb azerty, que la llista refusa un nom que no hi és, i que la tria sobreviu a un reinici |
| **`cfg turn`** | **la llesca de Lua que val un torn** (0.174.7): `cfg turn` diu el número en vigor i el de sèrie del build, `cfg turn 50000` el canvia **a l'acte** (el torn següent de l'app ja el fa servir) i el desa a l'NVS (`cfg/turn`) com a text decimal; el rang és de 2 000 (un bloc) a 200 000 i el que queda en vigor és el bloc sencer de dalt, o sigui que `cfg turn 20001` deixa 22 000 i `cfg turn` ho diu | que `run luaperf` diu `a turn of 50000 instructions` després del canvi i `a turn of 20000` després d'un reinici, que el número és el de `cfg turn` i `sys.turn()` alhora, i que un número fora del rang es refusa amb el rang a la línia (docs/20, docs/75) |
| **`cfg cursor delay`** | **el parpalleig de tots els cursors** (0.189.34, l'amo: *«Crea una opcio nova de cfg anomenada "cursor delay" Allarga el parpalleig del cursor a 850milis. Aquest valor es comú a tots els cursors del sistema»*): `cfg cursor delay` diu els mil·lisegons en vigor i el de sèrie del build, `cfg cursor delay 1200` els canvia **a l'acte** (el parpalleig següent ja el fa servir) i els desa a l'NVS (`cfg/cursor`) com a text decimal; el rang és de 100 a 5 000 ms i el número viu a `luabind`, que és el mòdul que té el rellotge del cursor | que la caixa d'una línia, la de diverses i el terminal del shell parpelleguen al mateix ritme, que `cfg` (sense res) diu `cursor delay: 850 ms`, que un número fora del rang o una paraula que no és un número es refusa amb els dos caps a la línia i **no mou** el que hi ha, i que `cfg cursor speed 300` no és una opció (docs/30, docs/90) |
| **`cfg boot`** | **el mot del dibuix de l'arrencada** (0.115.0, i un sol mot des de la 0.178.5): `cfg boot` en dona la llista amb el mot, la imatge que es dibuixaria ara i una estrella al mot en vigor; `cfg boot boot` el desa a l'NVS (`cfg/boot`). El dibuix que surt no el tria la persona: surt **a l'atzar** entre els que el disc porta (`boot-2.bmp`, `boot-3.bmp`, `boot-5.bmp`), o sigui que la línia `SPLASH` del log canvia d'una execució a l'altra i **un `--seed` la fixa** (docs/50) | que el log diu `CFG ... boot boot` i una línia `SPLASH /res/splash/boot-<n>.bmp` que és un dels tres dibuixos i mai `boot-alt`; que `cfg boot boot-alt` es refusa amb la llista, i que la prova de l'emulador compara el píxel del mig del vidre amb la imatge que ha escrit ella |
| **`repo`** (comanda del prompt, no app) | **les apps que té el repositori, dites pel repositori** (0.82.0): demana a l'API de continguts de GitHub el directori `apps/` de `lunokjod/lunokOS` —la versió crua d'aquella pàgina del navegador— i en llista les carpetes; **`repo info <app>`** (0.82.1) en llegeix el `manifest.json` cru i en fa una fitxa amb títol, versió, autor, entrada, extensió, plaques i descripció; **`repo install <app>`** (0.86.0) baixa el directori sencer —carpetes incloses— al disc que `cfg` diu, i a l'emulador es comprova amb una targeta de debò (`--sd`) i el curl d'aquesta màquina: `repo: images in /sd/apps/images, 11 files, 1 folder, 67494 bytes` | que el llistat arriba **sencer** (el JSON del directori `apps/` són **6 113 B i vuit carpetes** el 9/11, o sigui que va amb `http_download` a `/littlefs/http/apps` i es llegeix a trossos de 2 KB) i que surten les **vuit** carpetes amb el seu nom; que la fitxa cap en **2 KB de memòria** i que una app sense `entry` es diu `not a usable app`; a l'emulador necessita xarxa de debò o `--http-fake`, i amb `--no-wifi` diu que la placa no té ràdio |

## Fidelitat: què s'assembla i què no

| Aspecte | A l'emulador | A la placa |
|---|---|---|
| Nucli, Lua, VFS, promeses | **Idèntic** | Idèntic |
| **L'arrencada** (0.60.2) | **El que la placa fa abans que existeixi el nucli**: el bootloader llegeix la imatge de la placa —**2 097 008 B** a l'ATOM, **2 182 672 B** al Paper (3/11) i **2 286 000 B** al T-Koala (5/11), els `firmware.bin` de cada entorn— a **10 MB/s** (dual a 40 MHz, el mode amb què arrenca), i després el **test de PSRAM** d'ESP-IDF (`CONFIG_SPIRAM_MEMTEST`, actiu per defecte) escriu i llegeix els 4 MB mapejats a **20 MB/s** (quad a 40 MHz): **210 ms a l'ATOM i 638 ms al Paper**. L'emulador els paga abans del banner, i el prompt arriba quan arribaria al vidre: **0,39 s i 0,84 s** fins al prompt (abans, 0,19 i 0,20). `--no-delay` no els paga. El que **no** és del model: el que el ROM i el bootloader triguen a més de llegir la imatge, i el primer refresc del panell | El mateix, més el que triga el propi ROM |
| Resolució de camins i permisos | Idèntic | Idèntic |
| Sostre de memòria | **El de la placa, i no més**: l'ATOM contesta el sostre per defecte (64 KB, `Model::app_limit_kb` = 0, que vol dir «la placa no en diu cap»), el **Paper i el T-Koala contesten la PSRAM mapejada (4 096 KB, de 8 MB que en té el xip)**. `--mem-cap` el pot **baixar** per veure-hi el pic, i demanar-ne més es refusa amb el número que té el model. `sys.heap()` dona el pressupost de l'app (`free`, `used`, `limit`, `peak`) i la memòria extra del model (`extra_total`, `extra_free`), **i el que el xip té i el model no mapeja** (`extra_chip` menys `extra_total` = `himem_total`, 0.200.68: els quatre megabytes que el Paper té darrere del commutador i el T5S3 Pro té mapejats), i `mem` escriu els tres números del model (`Model::psram_kb` mapejats i `Model::psram_chip_kb` del xip) | 320 KB de SRAM al xip i, al Paper, **4 MB de PSRAM mapejada** on van els blocs de 4 KB en amunt (docs/75) |
| **RAM de debò, un heap de debò** (0.58.0, 0.60.0) | **Els dos casals del xip i un heap dins de cadascun** (`pal::set_memory_bytes`, `pal::memory_left`): `Model::free_heap_bytes` (338 864 B a l'ATOM, al Matrix i al T-Koala, 162 728 B al Paper) i `Model::extra_free_bytes` (4 095 KB al Paper i al T-Koala, cap als ATOM). El T-Koala hereta els dos números —la mateixa RAM del xip i la mateixa finestra de PSRAM— perquè encara no se n'ha pres cap al maquinari; docs/95 té l'ordre per fer-ho. Un casal és **una regió de bytes tallada en trossos** amb capçalera de 16 B —mida, mida del tros anterior, casal i si és pres— i els lliures van en una llista que l'assignador recorre: **el primer que hi cap es parteix** si el que en queda val la pena (48 B), i quan un bloc es deixa anar **es torna a ajuntar amb el veí lliure d'abans i el de després**. Els trossos que ja no es toquen queden separats, que és el que fa que una pàgina **no hi capigue amb el lliure total de sobres**: `mem` en diu el **bloc més gran** que hi cap ara (`HeapInfo::largest_free_bytes`, com `heap_caps_get_largest_free_block`) i no només el lliure. Un bloc que no cap al casal que vol va a l'altre, i un que no cap a cap dels dos **es refusa**. **El temps també es paga**: cada node de la llista que es recorre són **100 ns** (fins a setze, que és el que costa la cerca del xip) i un bloc que canvia de casal es copia a **20 MB/s**, que és el que dona la PSRAM en quad SPI a 40 MHz. Mesurat el 3/11: una taula de 400 000 enters (~6,4 MB) al Paper mor amb `lua: not enough memory` i la PSRAM torna sencera quan el bloc es deixa anar; 64 blocs de mides que no lliguen donen **cada byte** en alliberar-se. El que **no** és del model és la **pila de les tasques**: a l'emulador no n'hi ha (és el procés del PC) i `stack_free` torna −1 en lloc d'un número inventat (docs/75) | El `heap_caps_malloc` d'ESP-IDF amb les seves regions i el seu bitmap de nivells; i cada tasca té la seva pila, comptada en aquests 320 KB |
| **Rellotge de la CPU: el torn** (0.58.0) | **El que costa un torn del nucli, pagat després de cada torn** (`kTurnOverheadUs` = **850 µs**, la diferència mesurada a `docs/75`: 100 esperes d'1 ms triguen 199 ms a la placa i 115 ms al PC). Amb el model encès i el despatxament del venciment, 1 000 esperes d'1 ms triguen **2 107 ms** a l'emulador (1 064 ms amb `--no-delay`), i el que **no** es modela és la instrucció: no hi ha cap Xtensa aquí i el que costa una línia de Lua es cobra amb `--lua-cpu`, no amb el rellotge del PC | FreeRTOS despertant cada mil·lisegon amb els seus canvis de context, i la instrucció al ritme del vidre |
| **Imatges (0.63.0)** | **Els mateixos descodificadors, byte a byte**: `ui.image` obre el fitxer pel VFS de l'emulador i el passa per `lib/img`, que és el codi que compila també per a la placa —PNG, JPEG, BMP, GIF, ICO i netpbm—, i les files cauen al canvas amb el mateix empaquetament de quatre bits. **El que no és igual**: la transformada del JPEG és en coma flotant, i l'emulador en té de doble precisió i el xip de simple —les setze tintes són molt més gruixudes que la diferència, i les proves ho comproven amb un marge d'un nivell—; i el disc de la imatge es paga per la mateixa capa que cobra les lectures (docs/70, docs/75) | El mateix codi a 240 MHz: el que triga és la transformada i l'inflate, i el refresc de la tinta és molt més llarg |
| Cost d'una lectura | **Simulat per dispositiu** (`emu/disk.h`): la flash llegeix **blocs de 4 KB en 819 µs** (SPI nor a 40 MHz) més 60 de comanda, la targeta **sectors de 512 B en 410 µs** (10 MHz) més 200 de comanda, i la FRAM **90 µs per byte** (I2C a 100 kHz). Una escriptura a la flash paga els **setze programes de pàgina de 0,7 ms** que té un bloc de 4 KB —**11,2 ms**, el tPP típic del W25Q32JV, no els 0,4 ms que deia la primera taula— **i els 45 000 del sector que s'ha d'esborrar** (el tSE típic del mateix full de dades), que és d'on vénen els segons d'escriure un fitxer. **La NVS no paga el sector a cada clau**: el magatzem del xip afegeix entrades de 32 B a una pàgina de 4 KB i l'esborra quan s'omple, o sigui que una clau és **un programa de pàgina (0,7 ms)** i el sector de 45 ms cau **una vegada cada 126 claus** (`emu_nvs.cpp`), que és el que fa `nvs_set` i no el que fa un commit de littlefs (docs/70, docs/85) | Mil·lisegons de flash o SD |
| Cost d'un xip de la I2C | **Pels bytes que mou, a 100 kHz**: un byte són nou bits al fil —**90 µs**, el vuitè i l'acknowledge—, i la suma dels bytes de cada transacció és el que es paga. **Una mesura de l'aire** (SHT30, `env.read`) és el **tMEAS,m del full de dades, 4,5 ms típics i 6 de màxim**, més els deu bytes de la comanda i la resposta: **5,4 ms** mesurats a `stats`. **Una mesura del sensor de la Matrix** (MPU6886, `imu.read`) és l'adreça, el registre i els catorze bytes de la mesura, **1,5 ms**. **El rellotge** (BM8563) són deu bytes quan es llegeix a l'arrencada i quan s'hi escriu l'hora (`set_epoch`), **0,9 ms**. I el **FRAM** ja els pagava. La temperatura i la humitat triguen el que triguen perquè el xip mesura de debò; l'emulador no les inventa (docs/50, docs/85) | Unes desenes de mil·lisegons per mesura al xip de veritat (docs/95) |
| Cost d'un llum | **El que tarda el RMT a escriure el fil**: vint-i-quatre bits per llum a 1,25 µs són **30 µs per llum** i **80 µs de tancament**, o sigui **110 µs** al botó de l'Atom i **830 µs** al panell de 25 del Matrix, amb les interrupcions parades mentre dura (`led.show`). Mesurat a `stats`: **906 µs** de mitjana al Matrix, que inclou la resolució del despertar del PC (docs/50, docs/85) | El mateix, i un fil que no torna fins que el RMT ha acabat |
| Targeta (SD) | **Un directori del disc, i només si el model té ranura** (el Paper i el T-Koala): el mateix backend POSIX que la flash, o sigui que el que llegeix aquí llegeix a la placa. Es presenta com una targeta de **16 GB** amb el lliure del PC, i el que falta fins a 16 GB és l'ocupat | FATFS per SPI a la Paper: CS GPIO4, 10 MHz i el CS del panell (GPIO15) deseleccionat abans de tocar el bus. Al T-Koala: CS GPIO15, SCK GPIO14, MOSI GPIO13 i MISO GPIO12, a 10 MHz (docs/50) |
| El vidre de l'emulador (`Model::glass`) | **Un buffer que és el panell** (`emu::MemorySurface`, 4 bits per píxel): recorda **el rectangle brut de cada pintat** —el mateix que el driver del panell envia, marcat per cada escriptura i buidat a `flush`— i la qualitat que es va demanar, i en guarda els **vuit últims**. Des de la 0.22.0 **la pintada mou tinta** —un `du` deixa una part del que hi havia i acumula brutícia, un `gc16` neteja, i cinc de cada mil píxels fallen un nivell o dos— i des de la 0.23.0 **paga el bus**: 0,8 µs per byte a 10 MHz i 100 µs per fila, i `idle()` no diu que sí fins que han passat el bus i la tinta (docs/85). Des de la 0.64.0 **el parpelleig arriba a la finestra**: les esperes del vidre es fan a trossos de 10 ms i `pump_gui` hi entra entremig, o sigui que un `gc16` són dos fotogrames negres, dos de blancs, dos de negres i dos de blancs abans de la imatge (gravat a 25 fps, 4/11). Les proves hi corren amb el model fora (`--no-ink`). **I el gir és diferent**: girar-lo torna a fer el buffer, o sigui que l'emulador s'oblida del que hi havia, cosa que un vidre de tinta no fa mai | El vidre de veritat: la tinta hi queda i un gir obliga a tornar a enviar la pàgina sencera. La mesura de l'1/11, amb la barra de 28 files, era la mateixa a les dues bandes (1 985 ms a la placa, 1 970 a l'emulador, 1 954 al model) perquè la fila era una **inferència** d'1 100 µs; el 15/11 el driver va comptar les transaccions i una fila és de **cent microsegons**, o sigui que la pàgina d'avui és de **902 ms** (docs/95, E-11) |
| Desgast de la flash | No existeix | Existeix |
| Consum | No existeix | Existeix |
| Despertar de son | Simulat | Real o inexistent segons la placa |
| **El son, sencer, i només on n'hi ha** (0.200.75) | **El model diu si aquesta placa dorm** (`Model::sleeps`: els dos ATOM no, la resta sí) i d'aquí surten les tres coses: les capacitats (`kCapSleepLight`/`kCapSleepDeep` **no** hi són en un model que no dorm), la becaina i el `sleep` del propi banc. Un `sleep` en un ATOM de mentida s'atura amb `power: deep sleep refused by the board (this board does not sleep)` a la traça i el run segueix despert, que és el que fa la placa de debò (docs/50, docs/60) | El xip dorm de veritat: `esp_light_sleep_start` o un reinici |
| **El son amb les tecles vives** (0.189.25) | **El model diu si en té** (`Model::keys_wake`: el Paper sí, els ATOM no) i `sleep_with_the_keys()` acaba el procés com acaba un xip que reinicia, amb la línia `power: asleep with the keys awake (the emulator ends; the supply is kept)` a la traça. El que **no** s'imita és el repòs: un PC no pot deixar de consumir, i el número de mil·liamps del Paper en aquest mode no surt d'aquí (docs/50) | El corrent es queda posat i el xip dorm fins que es prem la tecla del dial (GPIO38) |
| L'hora entre execucions (0.59.0) | **La recorda com la recordaria la placa**: `clock.bin` porta l'època i el segon del PC en què es va escriure, i el temps que la placa ha estat desendollada se suma en llegir-la, que és el que fa una pila. Al Paper sempre (`source` = `"rtc"`), als ATOM només amb `--persist` (`"soc"`, perquè un reinici no buida el domini del RTC), i `--now` mana sobre les dues | La BM8563 amb pila al Paper, i el comptador del RTC del SoC als ATOM |
| Espai lliure (`fs.space`, `mounts`) | **La targeta sí**: és una targeta de **16 GB** i el lliure és el que queda de debò al disc del PC, així que el que falta fins a 16 GB es mostra com a **ocupat** (`free 6587 MB of 16384 MB`, 31/10). **La flash també**, des del 31/10: el total és el de la partició de la placa (`Model::disk_bytes`, 0x0E0000 = 917 504 B a l'Atom i 0xBE0000 = 12 451 840 B al Paper) i l'ocupat és el que sumen els fitxers del directori, amb el que quedi al disc del PC com a sostre (si el PC s'omple, es mostra com a ocupat). Mesurat a l'Atom: `/data littlefs rw  915701 of 917504 B free`. `/nvs` segueix dient `E_UNSUPPORTED` a les dues bandes, perquè guarda entrades i no bytes | Números de debò (`/littlefs` 634 880 B lliures de 917 504 el 30/10, i `/nvs` diu `E_UNSUPPORTED` a les dues bandes) |
| Port sèrie | stdin/stdout en mode cru, **i a la velocitat de la placa en les dues direccions**: 115 200 baud, o sigui 86,8 µs per byte. Els bytes **surten** per tandes de dos mil·lisegons com sortirien del cable en lloc de sortir tots de cop, i els que **arriben** es lliuren al nucli quan el fil els hauria portat, o sigui que una línia enganxada al terminal arriba durant el temps que trigaria a teclejar-se (0.60.1). Mesurat: 2 563 B costen 0,21 s (86,8 µs × 2 563 = 0,22 s); i un `help` sencer en un pseudo-terminal, **2 577 B en 0,79 s**, que és el fil (0,22 s) més les esperes del propi nucli entre línies. `--baud <n>` la canvia i `--baud 0` treu l'espera de les dues bandes | UART a 115 200 |
| Xarxa | **De mentida**: connecta a res en `--wifi` ms i no surt enlloc. **El que no és de mentida és el que es recorda**: des de la 0.59.0 el nom i la contrasenya van a la NVS (`lunoknet/ssid` i `wifidrv/pass`, com els desa la placa), o sigui que un run que arrenca després diu el mateix `network:` i `wifi connect` s'hi torna a posar | La de debò (`WiFi.begin`, que no espera) |
| Provisioning | **De mentida**: un AP que no existeix i unes credencials que surten de les opcions | El component d'Espressif: l'app ESP SoftAP Provisioning del telèfon el troba de debò |
| Pàgines (`http.get`) | **La pàgina és la de debò i el camí és el mateix**: la cua de peticions, la promesa, el termini que compta el nucli, el cos màxim i els codis `E_*` són els del nucli, i el cos i el codi són els que contesta el servidor. Qui la demana és `curl` en un procés d'aquesta màquina (`-q`, sense `~/.curlrc`, seguint fins a 10 redireccions, amb el certificat verificat contra les autoritats **d'aquesta màquina** i no contra el paquet del build), i l'emulador paga el que el servidor trigui de debò. Un `curl` que no hi és dona `E_HTTP` i ho diu a la consola; `--http-fake` torna la pàgina de mentida per a una prova que no ha de dependre de la xarxa. **El que no és igual**: els errors de certificat són els del magatzem d'aquesta màquina —un servidor amb una autoritat que el build no porta passa aquí i no a la placa, i al revés— i l'emulador no té la ràdio del model, o sigui que no paga el temps de l'associació ni el del paquet. **Una pàgina que va a un volum sí que paga el disc**: el cos es copia del fitxer de `curl` al volum per la mateixa capa que cobra les escriptures, o sigui que mig megabyte de flash són els seus 0,7 ms per cada 819 B (docs/70, docs/75) | `esp_http_client` amb TLS i el paquet d'autoritats del build; el codi, el cos i els errors de certificat són els de debò |
| Energia (`power.*`) | **De mentida i ho diu**: un model amb indicador (el Paper) contesta la bateria **sense que calgui res** —el `%` d'aquesta màquina passat per la corba de la cel·la, o 3 700 mV si la màquina no en té— i `--battery-mv` hi posa un número i mana; un model sense indicador (els ATOM) contesta `nil` sempre. I dormir vol dir que **el rellotge virtual salta** fins a l'hora demanada. El PC no s'atura. `poweroff` sí que és de debò en el que importa: **el model del Paper contesta que sí i el procés s'acaba** (l'estat de les memòries es desa en sortir, com en una apagada), i el model de l'ATOM contesta que no perquè no té control del seu corrent — l'emulador diu el que diu la placa | Bateria si la placa en té; el son és el de debò: `esp_light_sleep_start` i, en profund, la placa es reinicia; `poweroff` fa la seqüència del fabricant (GPIO23, GPIO5, GPIO2 i son profund) i la placa es queda sense corrent |
| Els llibres de la memòria (0.190.0) | **La taula és de la memòria que l'emulador simula** i no del PC: surt de la PSRAM del model quan hi és i de la RAM quan no, o sigui que `--mem-cap` la veu i un run que mesura un sostre no veu vuit kilobytes de més. El que **no** imita és el temps de la cerca: la fila d'un bloc es troba passejant la taula, i aquí això no costa res (docs/75) | La taula és un bloc de la PSRAM de debò i la cerca costa el que costa fer-la |
| Tornar d'un son profund | **No passa**: l'emulador no es reinicia enmig d'una crida, i per això les proves criden `kernel::power::restore_session()` a mà, que és exactament el que fa l'arrencada —i el despert per una alarma, que no la crida, es prova amb un `kernel::boot` sencer (0.189.182)—. **El que sí que és de debò és que la placa es pot deixar caure**: el model d'una placa amb xip de rellotge contesta `deep_powers_off()` que sí (0.189.182), o sigui que la política d'oci hi fa el seu camí sencer —`idle sleep`, el salt del rellotge, la finestra de l'alarma i una altra baixada— i un run sense `--gui` ho pot ensenyar | El xip es reinicia i arrenca: l'arrencada llegeix la nota del son i torna a obrir l'app amb `app.args.restore` |
| Velocitat del processador | **De mentida en el rellotge i de debò en el preu**: el PC no canvia de marxa, però el número es desa (arrenca a **160** i accepta 80, 160 i 240) i **el codi de l'app es cobra a aquesta velocitat** (`--lua-cpu`, 60 ns per instrucció a 160 MHz): un bucle que al vidre dura un segon aquí dura un mil·lisegon amb el model apagat i el que toqui amb ell encès. I el **torn** també es cobra: 850 µs després de cada torn (vegeu la fila del rellotge de la CPU). **I des de la 0.190.175 el model té el rang i el lock del xip** (`set_cpu_range` i `hold_cpu_top`): amb l'escala encesa el número va del terra al sostre amb el lock, igual que a la Paper, o sigui que un cas de la política veu la mateixa placa que el vidre | `esp_pm_configure` de debò a la placa (`CONFIG_PM_ENABLE`), amb l'APB i el tick de FreeRTOS movent-se amb ell |
| Llum (`led.*`) | **De mentida**: el color es desa i el test el pot preguntar (`emu::led_red()`… i `emu::led_frames()`, que compta els frames). El **nombre de llums és el del model** (1 a l'ATOM, 25 al Matrix, cap al Paper, **1 a la T5S3**) i **el sostre del canal també és del model** (0.192.35): **20** al panell del Matrix i **255** a una tira i al PWM d'una retroil·luminació —abans era el vint del Matrix a tots els models i la T5S3 es quedava al vuit per cent—; `emu::led_pixel(i, …)` en llegeix un. **I el paper de la llum, també** (0.192.35): la de la T5S3 és `kBacklight` —la del vidre, governada pel nivell de `cfg.backlight`— i la resta són `kLight`, que és el que el HAL de cada placa declara, o sigui que la fila *Breathe while charging* de Settings i el dim hi són com a la placa. Els efectes es proven **movent el rellotge a mà** (`emu::advance_ms`), que és la mateixa hora que llegeix el nucli: una respiració de cinc segons es mira en un mil·lisegon | El `neopixelWrite` i el frame d'RMT de debò, sobre el WS2812 o els 25 del panell a GPIO27; i la llum del vidre a la finestra es pinta com un llum de la tira i no com un paper il·luminat |
| Apps i manifest (`boards`) | **L'emulador és una placa, la que se li diu i és obligatori dir-la**: `--board m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `ttgo-t-koala`, `lilygo-t5s3-epaper-pro` o `m5-timer-camera-f`, i respon **aquell** nom (i la família `esp32`, que no és cap valor de `boards`, docs/40). Una app del seu model corre sense dir `emulator` al manifest; una d'un altre model hi surt llistada amb l'avís i `run` la refusa dient les plaques que vol i quina és aquesta. És el mateix criteri que a la placa, i per això provar-ho al PC vol dir alguna cosa (docs/40) | `apps` la llista amb el que necessita i `run` la refusa dient les plaques que vol i quina és aquesta |
| Sensor (`imu.read`) | **De mentida i a la mà del test**: contesta el que diuen les opcions (`--imu-*`), i `--imu-fail` és un xip que no hi és. El que es prova aquí és el camí de la dada —de Lua al HAL i de tornada a l'app— i no la qualitat de la mesura, que només es pot veure al maquinari | L'MPU6886 per la I2C interna, amb les escales del full del fabricant (docs/50) |
| Aire (`env.read`) | **De mentida i a la mà del test**: el model del Paper té sensor i els ATOM no, i les dues xifres són el que diuen `--env-celsius` i `--env-humidity`; `--env-fail` és un xip que hi és i no contesta, que és `E_IO` i no `E_UNSUPPORTED` | El SHT30 per la I2C interna: una comanda, sis bytes i dos CRCs (docs/50). **L'emulador no té bus**: no hi ha cap clock stretching que es pugui comptar, així que un sensor que l'emulador llegeix bé pot ser un sensor que la placa dona per mort (va passar l'1/11: `env yes` al PC i `env no` a la placa, docs/50) |
| Tecles (`button.*`, `on_button`) | **De mentida i a la mà del test o del ratolí**: `emu::press_button(true/false)` prem la principal i `emu::press_key(n, true/false)` qualsevol de les tecles **del model** (fins a tres; una a l'ATOM i al Matrix, tres al Paper, cap al T-Koala), i amb `--gui` els botons de la finestra fan el mateix amb un clic. El temps que es compta és el del PC. La forma, però, encara és la de la Paper a tots els models: un dial compost a la cara **dreta** (`centre`, `up` i `down`), o sigui que una app que tria per posició es pot provar al PC. Fer que la forma segueixi el model és el que queda de M8 (docs/90) | El GPIO39 de l'ATOM i les tres de la Paper; el T-Koala només té RST, que no és una tecla, amb 10 ms de rebot |
| Tàctil (`touch.*`) | **Un GT911 simulat** (`Model::touch`, `emu::Gt911Panel`): el marc de la pàgina, dos dits, la mida del contacte i les tres transaccions del bus a 100 kHz (**800, 1 830 i 2 550 µs** segons els dits). **Escombra sol i dona el marc una vegada**, o sigui que un lector més ràpid que el vidre llegeix «ningú» la meitat de les vegades (docs/85) | El GT911 de debò: el mateix protocol, i a sobre un bus que comparteix amb el rellotge, la FRAM i el SHT30, amb clock stretching de fins a 6 ms del sensor i NAKs possibles |
| LoRa (`lora`, l'app `lora`) | **De mentida i només a la T5S3** (0.192.49): `Model::lora` i un espectre inventat —tres nodes de 868 i una portadora a 433,92— que es declara aquí a sobre. El que imita és el contracte del SX1262 i no el fil (docs/50, docs/85) |
| Bluetooth (`bt`, `bt host`) | **De mentida, i només on el build del model en té** (0.190.200): `Model::bt` és cert a l'ATOM, al Matrix, a la Paper i a la T5S3 —les quatre que porten NimBLE al seu `sdkconfig`— i fals al T-Koala i al devkit. Allà on n'hi ha, l'exploració troba una taula d'aparells d'aquest binari —un teclat, un ratolí, un telèfon, una televisió i un que no diu com es diu—, amb adreces `C0:FF:EE:…` que no existeixen enlloc, i `--bt-scan <n>` en tria quants. `--bt-connected` fingeix un mòbil a l'altre cap del nostre teclat i `--bt-type <s>` fa que aquell teclat escrigui pel camí de debò quan es lliga, que és l'única manera de provar el report HID sense un teclat a la mà (docs/50, docs/85) |

**I el que sobreviu d'un run a l'altre, comprovat a l'emulador el 3/11 amb la 0.59.0** i el mateix
`--state` a cada run: `wifi add mynet secret` deixa `nvs/lunoknet/ssid` (`mynet`) i
`nvs/wifidrv/pass` (`secret`), i el run següent diu **`network: mynet`** abans de fer res i
`wifi connect` s'hi torna a posar; `wifi forget` esborra el nom i `wifi` torna a dir `network: none`.
**I des de la 0.200.47 la llista sencera sobreviu**: `nvs/lunoknet/list` porta les xarxes i `nvs/lunoknet/last` el punter, o
sigui que el run següent comença la volta per la que va contestar —comprovat amb `--wifi-only` canviant de run en run—. A l'ATOM, un `rtc.bin` començat amb `ABCD` torna a zeros
després d'un run sense `--persist` i **hi és amb `--persist`** (un reinici no apaga el domini del
RTC); al Paper hi és sempre. I l'hora: `--now 1700000000` al Paper i, al run següent sense `--now`,
la línia és **`[CLOCK] source rtc epoch …`** i el número ha crescut amb el temps que l'emulador ha estat
parat (la pila compta); a l'ATOM sense `--persist` torna a **`source none epoch 0`** i amb
`--persist` a **`source soc`**.

**I el banc de commutació del xip no es simula** (0.190.173): la Paper i el Koala tenen quatre megabytes
més de PSRAM darrere el `himem`, i a l'emulador el model respon **zero** a `himem_bytes` —el banc és
maquinari del xip, i un emulador que digués que en té i no pogués escriure-hi seria pitjor que un que no
en té—: `mem` no en treu la línia i `mem himem` diu `this chip has no bank switcher`. A la placa, `mem`
en dona el lliure, el total i la finestra i `mem himem` n'escriu i en rellegeix 32 KB (docs/50, docs/75).

**Comprovat a l'emulador el 31/10 amb la 0.8.2**, amb `--board m5stack-paper --sd <dir>` i un guió:
`mem` diu `extra memory 4096 of 4096 KB usable, of 8192 KB on the chip (psram)`, `mounts` diu
**`mounts: 9`** (amb `/rtc` i `/fram` entremig, i `/nvs` donant `entries 1`), `mounts` en llista
nou amb els bytes de cadascun, i `help` ensenya `sleep at <epoch seconds>`. La línia `free heap`
**també hi és des de la 0.58.0** i dona **el número del model i no un d'inventat** —`free heap
162728` al Paper, `338864` als ATOM, que és el que la placa diu al prompt (docs/75)—, perquè el
emulador porta el llibre dels dos casals de la memòria (vegeu la fila de la RAM). I des de la 0.60.0 la
línia del **`largest block`** hi és i diu el que el lliure no diu: al prompt del Paper, `free heap
162728` i `largest block 162712` (el bloc sencer menys la capçalera); després d'una app que demana memòria i del
seu `sys.gc('full')`, el lliure torna a **162728** i el bloc més gran es queda a **154416**, que és
la fragmentació que deixa un app d'un megabyte (mesurat el 3/11).

**I la capa de controls diu el mateix a les dues bandes** (1/11, 0.19.0): una pàgina amb capes dona **les sis
línies iguals** a l'emulador amb el vidre del model i a la Paper —els comptes `1 / 1 / 2`, el pare al slot 3, el marc
sense vista i `canvas (gone)`—, o sigui que la composició i el dany que es proven aquí són els que passen
allà (docs/95, E-8). L'única cosa que l'emulador no pot dir és el **temps de tinta**, que és justament el que
`docs/95` encara té pendent.

**El que encara no fa.** El maquinari fals **ja segueix el model** —capacitats, llums, nombre de tecles,
sensor, indicador de bateria, ranura i FRAM surten de `emu::model()`—, i el que queda és la **forma de
les tecles**: el dial compost de la Paper és el de tots els models, quan el model de l'ATOM n'hauria
de tenir una de simple a la cara de dalt. Prémer una tecla **a mà** sí que es pot: amb `--gui`, el ratolí
sobre la tira de tecles crida `emu::press_key` (i la secció de la finestra ho diu). La forma de les
tecles és a [`90 · Full de ruta`](90-full-de-ruta.md), M8.

**I una línia del log que no hi cap ho diu** (0.189.139): the buffer of a line is a hundred and ninety-two characters —it was a
hundred and sixty, and the line of a paint of the panel —the rectangle, the page, the rows, the two milliseconds and the
style— is exactly a hundred and sixty, so it was cut at `... ms of ink before i`— and what does not fit ends in **three dots**.
The owner read that line and asked whether the `(` had ever been closed: it had, and the answer was a cap, not a format
(docs/30, docs/50).

**I el log de l'emulador és el de la placa** (1/11, 0.20.0): les mateixes línies amb la mateixa forma
(`[I][CFG] /cfg on littlefs (asked for littlefs)`, `[I][UI] view 540x892 at 0,48, 240840 bytes of
canvas`) i els mateixos comptadors, amb una diferència que és honesta i s'ha de saber: **a l'emulador el temps
d'un dispositiu és el del PC**. `vfs.list` pot costar 40 ms aquí per la lectura simulada d'1 ms per
fitxer. Des de la 0.22.0 una pintada **sí que costa** el que costa la seva qualitat —450 ms un `gc16`,
120 un `du`— i des de la 0.23.0 hi entra també el bus de la regió, 0,8 µs per byte i 1 100 µs per fila,
que és el que fa que `glass.flush` a `stats` ensenyi mig segon per una pàgina. El que es mesura aquí és
**quantes vegades** es demana una cosa i quin camí es pren; el que costa de debò amb el maquinari de debò
es mesura a la placa (docs/95).

## El comptador del heap, que aquí no ve del mateix lloc (0.200.72)

A la placa els comptes del heap els alimenten els ganxos de l'IDF (`CONFIG_HEAP_USE_HOOKS`, cridats des de `heap_caps_malloc` i
`heap_caps_free`). Aquí no hi ha IDF, o sigui que els alimenta el repartidor de `pal_host`, que és el punt més baix que té aquesta
banda —i el lloc equivalent, perquè a l'emulador tota la memòria que el sistema i les apps demanen passa per `pal::extra_memory()`—.
El contracte és el mateix (`mem count off|big|all`, les mateixes sumes, i «no comptat» en lloc d'un zero) i per això la prova dels tres
nivells és de `test_pal`, sense cap placa. **El que no es pot provar aquí és que el ganxo de l'IDF estigui enllaçat**, que és el que es
mira amb `nm` al binari d'una banda: una referència feble no treu cap objecte d'un arxiu, i els ganxos han de viure en un fitxer que
l'enllaçador ja s'emporta (docs/75, docs/80).

## Consell de treball

1. Escriure l'app amb l'emulador, amb `--mem-cap` posat al número de la placa.
2. Passar-la al guió de proves en mode lot abans de tocar la placa.
3. Flashejar i provar-hi **només** el que l'emulador no pot dir: temps, memòria real i port sèrie.
4. Si una cosa funciona a la placa i no a l'emulador, és un error del sistema i s'arregla; si funciona
   a l'emulador i no a la placa, és una diferència de maquinari i s'apunta a la fitxa de la placa.

## El que no s'ha de fer

- No afegir a l'emulador cap comoditat que la placa no tingui (per exemple, fer que `console.read_line`
  torni de seguida). L'emulador ha de ser **avorrit**: si divergeix, deixa de servir.
- No fer servir l'emulador per amagar un `#include <Arduino.h>` que s'ha colat al nucli. El `grep` del
  `80 · Compilació i proves` és el que ho vigila.
- **No fer les proves gràfiques al `DISPLAY` de l'usuari.** La finestra de l'emulador s'obre en un X
  virtual (`xvfb-run -a`) o en un `DISPLAY` propi, i es tanca en acabar; el ratolí, el focus i les
  finestres de qui treballa no es toquen.
- **Cap app de sonda al disc de l'emulador sense que la demani l'amo** (14/11). `build/disk/<env>/apps`
  és el disc del repositori: una app d'escombraries que només serveix per mirar un repintat
  (`clrcheck` en va ser una) no s'hi deixa, ni tan sols mentre dura la mesura si algú altre ho ha de
  veure. Es mesura amb una app del repositori, amb `--dump` o amb una prova escrita; si de debò cal una
  app nova, **es pregunta abans** (docs/40).

## El cel de mentida (0.192.63)

**El model de la T5S3 diu que porta un receptor GNSS i l'emulador en dona un** (`lib/hal_emulator/src/emu_gps.cpp`), perquè una
pàgina del cel sense cel no es pot provar: una pantalla buida no distingeix «encara no hi ha posició» de «el driver no llegeix
res». El que fa és el que fa un receptor de debò, amb les seves tres fases: **el primer segon no mesura res** (l'SNR és zero i
encara no hi ha cel), **als sis segons té posició** —com un M10Q escalfat, i prou poc per no fer esperar una prova mitja hora— i
després **camina**: un metre i mig per segon cap al nord-est des de la plaça de Catalunya (41,387 °N i 2,170 °E), amb deu
satèl·lits al seu horitzó, els que compta per a la posició i l'hora del cel que avança amb el rellotge de la placa —minuts i
hores que giren, perquè un cel que digués sempre el mateix minut faria tornar enrere el rellotge de la placa a cada resincronització
(1.0.17)—. El camí són **centímetres convertits a set xifres de grau** i no unes dècimes: amb el divisor d'abans el passeig anava
cent vegades més a poc a poc del que diu aquest paràgraf, i el registre del GPS escrit per l'emulador semblava el d'una placa quieta.

**No hi ha cap UART ni cap NMEA**: el que s'imita és `hal::IGps` i no el cable, o sigui que els sis segons, el sondeig de bauds
i el segall de les frases són del driver de la placa i no de l'emulador. El que sí que és igual és el contracte: el mòdul es diu
`MIA-M10Q`, contesta a 38 400 bauds i `gps.poll` compta una frase per pregunta. **I com que el rellotge del cel és un altre que el
de la placa** —el model hi posa el 26 de novembre de 2026 a les 13:30 UTC—, la sincronització de Settings→Clock es pot veure de
debò: `cfg gpssync on` fa sortir `[I][GPS] the clock is the sky's: …` amb el número que s'ha mogut (docs/30, docs/60).

## Mirar la pàgina: `--dump`

`--dump <fitxer>` escriu **el vidre sencer** a un PGM de vuit bits per píxel després de cada pintada, o sigui que el
fitxer que queda és l'última pantalla de la tirada. És la manera de mirar què dibuixa el sistema des d'una sessió que
no té finestra: `run editor` amb `--dump /tmp/p3.pgm` i el PGM es converteix amb qualsevol eina (amb Python,
`PIL.Image.open('/tmp/p3.pgm').save('/tmp/p3.png')`). No canvia res del que l'emulador simula; encén el vidre com ho fa
`--gui` i prou.

**`--dump` no és mai el que hi ha a la pila (8/11).** `emu::Options` és una estructura plana, sense constructor, i
fins a l'0.151.1 no tenia cap valor per defecte: un `emu::Options opts;` era el que hi hagués a la pila, i un `dump`
escombraries és un PGM del vidre **escrit a un nom de fitxer escombraries a cada pintada**. Amb els 540×960 del
Paper, cada fitxer fa exactament 518 415 octets (15 de capçalera i 518 400 de píxels), i se'n van ajuntar més de
quaranta a l'arrel del projecte en una tarda de proves: cinc fitxers de prova que deien `emu::Options opts;` i la
línia del `tearDown` que en deia `emu::Options fresh;`. Ara **cada camp té el seu valor per defecte** (`nullptr`,
`0`, `false`, que és el que ja tenia el global `g_options`, que s'inicialitza a zero, així que res no es comporta
diferent) i tot lloc que en declara un ho diu amb claus (`emu::Options opts{};`). L'emulador ja ho tapava des del
principi: `parse()` posa `opts.dump = nullptr` abans de mirar els arguments.
