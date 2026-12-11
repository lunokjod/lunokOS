# 80 · Compilació i proves

### Els components de la càmera i l'mDNS (1.1.0, docs/47)

`src/idf_component.yml` en porta dos de nous, tots dos del registre d'Espressif i tots dos **pinned pel gestor de components
d'aquesta IDF**:

| Component | Versió | Per què aquesta |
|---|---|---|
| `espressif/esp32-camera` | **2.0.8** | de la 2.0.9 ençà el seu manifest porta `repository_info`, que el gestor de la IDF 5.1.2 no coneix («Invalid manifest format / Unknown keys») |
| `espressif/mdns` | **1.1.0** | el mateix, des de la 1.2.0 |

Els dos es compilen a **totes** les bandes i el que decideix qui els enllaça és el codi: `LUNOK_WEB` i `LUNOK_MDNS` només són a
`m5-timer-camera-f-idf` (`platformio.ini`) i `lib/hal_timercam` és a `lib_ignore` de les altres, o sigui que el que no es crida no
arriba al binari. **La banda de la càmera fa 2 010 137 B de 2 621 440** (76,7 % de la partició) amb el sensor, l'HTTPS i l'mDNS a
dins.

Tres coses d'aquesta banda no són òbvies i costen una estona si es descobreixen provant:

- **`CONFIG_ESP_HTTPS_SERVER_ENABLE`** (no `CONFIG_ESP_TLS_SERVER`) és el símbol que fa que `esp_https_server` tingui codi; sense
  ell el capçol hi és i `httpd_ssl_start` no, i l'enllaç falla amb `undefined reference` (docs/50);
- **`esp_https_server` s'ha de requereix des del `main`** (`src/CMakeLists.txt`, sota el mateix símbol): una llibreria de PIO no
  declara components de la IDF, i la IDF no sap que `lib/hal_esp32` els demana;
- **el capçol del servidor HTTPS va amb un `-I`** a l'env de la càmera, perquè la llista de camins que PIO dona a una llibreria es
  va calcular abans d'encendre el símbol.
**I el watchdog d'aquesta banda és a trenta segons** (`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30`): el primer arrencada fa la clau **EC
P-256** i la firma del certificat amb mbedTLS dins el torn del nucli, i a 80 MHz això passa dels cinc segons de sèrie. Es va veure a
la placa: `task_wdt: IDLE (CPU 1) … CPU 1: pal_line`, que és el que aquest projecte ja té escrit com «la placa morta» a
`console_line.cpp`. **No reinicia** (`CONFIG_ESP_TASK_WDT_PANIC` no hi és) però sembla que pengi, i no ho fa: està fent feina. Puja
el temps i passa una vegada per placa, perquè el certificat queda al disc (docs/47, docs/95).
**I aquesta màquina no resol `api.components.espressif.com`** (el registre de components d'Espressif): el primer build que ha de
**resoldre** les dependències es fa amb la URL de l'API pel host públic, que és el mateix servei:

```sh
IDF_COMPONENT_REGISTRY_URL=https://components.espressif.com/api/ pio run -e m5-timer-camera-f-idf
```

Un cop escrit `dependencies.lock` i els components a `managed_components/`, els builds següents no necessiten res (es va provar:
set segons i cap xarxa).


## Deu entorns

**Les vuit bandes són d'ESP-IDF i prou** (0.190.171, l'amo: *«ara desfes-te dels env's d'arduino que ja tenim a esp_idf»*): cada placa
va tenir el seu entorn d'Arduino i el seu d'IDF mentre la migració es provava, i el dia que els sis van compilar en verd els d'Arduino
van marxar de `platformio.ini`. **No s'ha esborrat cap fitxer** —les fitxes de `boards/`, els `lib/hal_*` i el codi que les portes
comparteixen es queden—, i els noms vells ja no són cap entorn: `-e m5-atom` respon `UnknownEnv`, i qui vulgui el mateix xip ha de dir
`-e m5-atom-lite-idf`. Queden doncs **deu**: les vuit bandes —l'ATOM Lite compta doble, perquè el mateix xip es compila amb dues
ràdios, i la vuitena és la **`m5-timer-camera-f-idf`** des de la 1.0.20 (docs/50)—, l'emulador i les proves.

**I el nom diu la placa i la ràdio** (0.200.75, l'amo: *«posa ben clar m5-atom-lite-idf i m5-atom-lite-bluedroid-idf»*): `m5-atom-idf`
es va dir així mentre l'ATOM era un de sol; el dia que el mateix xip es va haver de compilar amb Bluedroid i l'A2DP, dues files
«atom» i «atom lite» sense dir la ràdio eren dues línies que no es podien llegir, o sigui que el pla és `m5-atom-lite-idf` i el de la
pila del fabricant `m5-atom-lite-bluedroid-idf`.

| Entorn | Plataforma | Per a què |
|---|---|---|
| `lilygo-t5s3-idf` | espressif32 + **ESP-IDF** (5.1.2) | **La T5 E-Paper S3 Pro amb el `sdkconfig` a les nostres mans** (0.190.90): 64 B de línia de memòria cau, que és el que fa que el vidre vagi a **20 MHz** en lloc de 10, el flaix en **QIO** com la guia del fabricant (0.190.99), i 600 KB menys de flaix i 30 KB menys de RAM que la mateixa placa amb Arduino. És l'única banda del projecte que no és un ESP32-D0WDQ6: el xip és un **ESP32-S3** (docs/50) |
| `esp32-devkit-idf` | espressif32 + **ESP-IDF** (5.1.2) | **La placa del mínim amb el `sdkconfig` a les nostres mans** (0.190.170): 4 MB, sense PSRAM, la mateixa configuració que l'ATOM. 21,7% de RAM i 57,7% de flash |
| `ttgo-t-koala-idf` | espressif32 + **ESP-IDF** (5.1.2) | **El T-Koala amb el `sdkconfig` a les nostres mans** (0.190.170): WROVER-B amb **PSRAM QSPI** i el flaix en QIO, o sigui la configuració del Paper amb la taula de 4 MB. El HAL compta la PSRAM al heap, com el del Paper. 21,9% de RAM i 62,7% de flash |
| `m5-atom-lite-idf` | espressif32 + **ESP-IDF** (5.1.2) | **L'ATOM Lite amb el `sdkconfig` a les nostres mans** (0.190.168, i el nom des de la 0.200.75): 4 MB de flaix, 327 KB de RAM i **cap PSRAM**, o sigui que la seva configuració no porta ni els canaris del heap ni el TLS a la PSRAM, i la WiFi va fora de la IRAM. El seu llum és una tira de WS2812 la trama de la qual s'escriu amb el RMT de la IDF (`rmt_write_items`) quan el nucli d'Arduino no hi és. **NimBLE i el BLE sol**, que és el que fa servir el teclat. 28,3% de RAM i 86,9% de flash |
| `m5-atom-lite-bluedroid-idf` | espressif32 + **ESP-IDF** (5.1.2) | **El mateix xip amb la pila del fabricant i l'A2DP** (0.200.75, l'amo: *«en aquest usarem bluedroid enlloc de nimble, usarem A2DP per enviar tons a un altaveu bluetooth»*): Bluedroid amb el Classic encès i la font d'A2DP, que és l'única manera de fer sonar un altaveu des d'aquest xip —NimBLE no té Classic en aquesta IDF (docs/50)—. Porta les tres apps que la fan servir —`speaker`, `tones` i `elise`— i **no** porta NimBLE. 33,0% de RAM i 93,3% de flash, o sigui **174 759 B de ranura** per créixer (docs/75) |
| `m5-atom-matrix-idf` | espressif32 + **ESP-IDF** (5.1.2) | **El Matrix amb el `sdkconfig` de l'ATOM** (0.190.169): el mateix xip, la identitat de `board_matrix` i la demo `rainbow` al disc. **Escrit sencer i sense `extends`**: amb el pare, la compilació d'IDF ajunta els `-I` dels dos i `board_atom` va primer —el build deia `m5stack-atom` a `sys.board` i la tira era la de l'AIRE—, i `build_unflags` no el treu. El HAL és el de l'ATOM i el que canvia és qui diu quin board és |
| `m5-paper-idf` | espressif32 + **ESP-IDF** (5.1.2) | **La M5 Paper amb el `sdkconfig` a les nostres mans** (0.190.166, l'amo: *«Fes una placa nova, la m5-paper-idf, migrarem aquesta placa a esp_idf»*): el HAL del Paper ja parlava la IDF i el panell és el `esp32_it8951` del sistema, o sigui que el que canvia és l'entorn —`boards/m5stack-paper.json` declara els dos frameworks i la configuració és `sdkconfig.defaults.m5-paper-idf`, que no es pot confondre amb el generat `sdkconfig.m5-paper-idf`—. La WiFi va **fora de la IRAM** perquè aquest build no hi cabia per 624 bytes | **I des de la 0.190.201 aquest entorn porta el Bluetooth** —NimBLE, amb el controlador en mode BLE-only, que a l'ESP32 clàssic sí que existeix— i això es va pagar amb IRAM: `region iram0_0_seg overflowed by 21296 bytes` fins que es va declarar la **revisió 3** del xip (el `ESP32-D0WDQ6-V3` de docs/50), que treu el `CONFIG_SPIRAM_CACHE_WORKAROUND` i la mitja libc que se n'anava a la IRAM, i fins que la IDF es va compilar amb `-Os`. Avui la imatge és **més petita** que abans del ràdio: 2 006 397 B.
| `emulator` | native | El mateix codi compilat per al PC |
| `test` | native | Les proves natives (Unity) |

```ini
[platformio]
default_envs = test
boards_dir = boards        ; el Paper no és una placa que la plataforma conegui

[env:m5-atom-lite-idf]
platform = espressif32@6.5.0
board = m5stack-atom
framework = espidf
board_build.partitions = partitions.csv
board_build.filesystem = littlefs
custom_apps_in_disk = no
extra_scripts =
    pre:tools/make_disk.py
    pre:tools/check_fs_names.py
monitor_speed = 115200
monitor_rts = 0
monitor_dtr = 0
; **La configuració d'aquesta placa i no la d'una altra**: `sdkconfig.defaults.<env>` és el que es
; llegeix quan el `sdkconfig.<env>` generat encara no existeix (vegeu més avall).
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.m5-atom-lite-idf"
build_flags =
    -std=gnu++11
    -Ilib/board_atom/include
    -DLUNOK_HOME_APP=\"\"
    -Wno-error=cpp                 ; els quatre `-Wno-error` són iguals a les vuit bandes (docs/50)
    -Wno-deprecated-declarations
    -Wno-error=format
    -Wno-error=volatile
lib_ignore = board_t5s3, hal_t5s3, hal_emulator, pal_host, board_matrix, board_paper,
             board_esp32, board_tkoala, hal_tkoala, hal_paper, …
; i les de xarxa d'Arduino, que no són d'aquest build però que la plataforma ofereix igualment

[env:m5-atom-matrix-idf]
; **Escrit sencer i no `extends = env:m5-atom-lite-idf`**: amb el pare, la compilació d'IDF ajunta els `-I`
; dels dos i `board_atom` va primer, i `build_unflags` no el treu (0.190.169, docs/50).
platform = espressif32@6.5.0
board = m5stack-atom
framework = espidf
custom_apps = rainbow
build_flags = -std=gnu++11 -Ilib/board_matrix/include …    ; la resta, com l'ATOM

[env:esp32-devkit-idf]
platform = espressif32@6.5.0
board = esp32dev
framework = espidf
board_build.partitions = partitions.csv
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.esp32-devkit-idf"
build_flags = -std=gnu++11 -Ilib/board_esp32/include …

[env:ttgo-t-koala-idf]
platform = espressif32@6.5.0
board = ttgo-t-koala          ; boards/ttgo-t-koala.json: WROVER-B, PSRAM QSPI, QIO (docs/50)
framework = espidf
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.ttgo-t-koala-idf"
build_flags = -std=gnu++11 -Ilib/board_tkoala/include …

[env:lilygo-t5s3-idf]
platform = espressif32@6.5.0
board = lilygo-t5s3-epaper-pro
framework = espidf
board_build.partitions = partitions_16mb.csv   ; 4 MB d'app i 11,9 MB de disc (docs/70)
board_build.filesystem = littlefs
custom_apps_in_disk = yes
build_flags = -std=gnu++11 -Ilib/board_t5s3/include -DLUNOK_CONSOLE_USB=1 …

[env:m5-paper-idf]
platform = espressif32@6.5.0
board = m5stack-paper
framework = espidf
board_build.partitions = partitions_16mb.csv
board_build.filesystem = littlefs
board_build.cmake_extra_args =
    -DSDKCONFIG_DEFAULTS="${PROJECT_DIR}/sdkconfig.defaults.m5-paper-idf"
build_flags = -std=gnu++11 -Ilib/board_paper/include -DLUNOK_HOME_APP=\"home_eink\" …
; hal_esp32 no s'ignora: és el que aquesta placa comparteix amb l'ATOM (docs/50)

[env:emulator]
platform = native
build_unflags = -std=gnu++11 -std=gnu++14 -std=gnu++17
build_flags = -std=c++11 -Ilib/hal_emulator/include
; SDL2 quan hi és, X11 de reserva, o cap finestra: ho tria aquest script (docs/85).
extra_scripts = pre:tools/make_disk.py, pre:tools/select_gui.py
lib_ignore = hal_atom, hal_paper, hal_esp32, hal_t5s3, pal_esp32,
             board_atom, board_matrix, board_paper, board_esp32, board_tkoala, hal_tkoala

[env:test]
platform = native
test_framework = unity
test_build_src = yes
build_unflags = -std=gnu++11 -std=gnu++14 -std=gnu++17
build_flags = -std=c++11 -Ilib/hal_emulator/include
lib_ignore = hal_atom, hal_paper, hal_esp32, hal_t5s3, pal_esp32,
             board_atom, board_matrix, board_paper, board_esp32, board_tkoala, hal_tkoala
```

El text de debò és a `platformio.ini`, amb un comentari per línia; aquí n'hi ha la forma. Les
llibreries de xarxa d'Arduino són fora del build a posta (docs/50), i **cada entorn ignora les
identitats de les altres sis plaques** perquè el build en vegi exactament una; l'emulador no en té cap
de `lib/board_*` i porta la seva a `lib/hal_emulator/include/board/`.
**L'emulador no enllaça res per a la xarxa**: la pàgina que demana `http` la baixa el `curl` d'aquesta
màquina, en un procés fill, i un `curl` que no hi sigui no trenca el build — la petició respon
`E_HTTP` i ho diu a la consola (docs/85).
`extra_scripts = pre:tools/check_fs_names.py` és a tots els entorns de placa, els sis: l'eina de la
imatge de LittleFS deixa caure en silenci qualsevol nom de `data/` més llarg de 32 caràcters i tot i
així diu SUCCESS, i aquest script ho converteix en un build fallit (docs/70).

**I el mateix amb els permisos de cada app** (1.0.0): `pre:tools/check_permissions.py` és a tots els entorns —les vuit
bandes, l'emulador i la suite— i refusa l'app el manifest de la qual no diu les taules del sistema que el seu codi fa servir,
o que en diu una que no toca. És el que converteix «aquesta app peta amb `attempt to index a nil value`» en una línia del
build que diu quina app i quina taula, i el motiu pel qual la regla de `permissions` es pot fer complir sense revisar
cinquanta-quatre apps a mà (`--write` les escriu totes quan cal, docs/40).

Sis coses que aquesta configuració fa complir:

1. **C++11 a tot arreu.** Els vuit entorns de placa compilen amb `-std=gnu++11` —cada un ho torna a dir a `build_flags`— i el PC
   amb `-std=c++11`; si el codi del PC fes servir C++17, el projecte es trencaria en silenci quan arribés a la placa. Es compila
   igual a tot arreu i s'acaba el problema.
2. **Els avisos són errors, però només els nostres.** A cada `library.json` hi ha
   `"build": {"flags": ["-Wall", "-Wextra", "-Werror"]}`. No es posa a `build_flags` perquè també
   s'aplicaria a **la IDF**, que té avisos propis —les seves capçaleres (`driver/adc.h`, `uart_ll.h`) i els `printf` d'epdiy— i
   no és feina d'aquest projecte arreglar-los: per això cada entorn de placa hi té els quatre `-Wno-error` (docs/50). Així el
   build surt net i el nostre codi no en passa ni un.
3. **`lib_ignore` i `src/board_link.cpp`.** Cada entorn no veu mai el codi de les altres plaques: ho
   diuen el `lib_ignore` i el camí d'inclusió (`-Ilib/board_<id>/include`), que és el que fa que
   `#include "board/identity.h"` i `#include "board/impl.h"` resolguin a la placa d'aquest entorn i no
   a les altres. (L'emulador i les proves no tenen cap `lib/board_*`: la seva identitat és dins
   `lib/hal_emulator/include/board/`.) Però això sol no n'hi prou: PlatformIO descobreix les llibreries
   de `lib/` seguint els
   `#include`, i com que `board/impl.h` no es diu com cap llibreria (`hal_atom`, `pal_esp32`…), sense
   ningú que les anomeni (`undefined reference to hal::platform()`) no es compilen mai.
   `src/board_link.cpp` inclou `board/impl.h`, que és l'únic fitxer que arrossega `hal_atom.h` +
   `pal_esp32.h` (o `hal_emulator.h` + `pal_host.h`), i per això les proves també compilen `src/`.
   La identitat de cada placa és una llibreria de capçaleres (`lib/board_<id>/`) i `lib_ignore` deixa
   només la de l'entorn: `hal_atom` serveix dues plaques, i dues capçaleres amb aquest nom al camí
   farien que l'ordre decidís, en silenci (docs/50). Fora de `lib/` no hi poden ser: el cercador de
   dependències només segueix capçaleres de llibreries (mesurat el 31/10, docs/50).
4. **Els punts d'entrada.** `src/main_idf.cpp` és el d'ara: `app_main` sota `ESP_PLATFORM && !ARDUINO`, amb el mateix cos que el
   `setup()`/`loop()` de la placa i les capçaleres de la IDF que el nostre codi fa servir citades allà perquè el cercador de
   dependències les vegi. `src/main.cpp` només compila sota `ARDUINO` —cap entorn no el defineix, o sigui que és un stub avui, i
   es queda perquè PlatformIO es nega a compilar un entorn el `src/` del qual queda buit— i el `main()` de l'emulador viu a
   `lib/hal_emulator/`, tancat amb `#if !defined(UNIT_TEST) && !defined(PIO_UNIT_TESTING)` perquè quan corre `pio test` mana el
   `main` de les proves.
5. **Qui depèn de qui ho diu `library.json`.** El cercador de dependències de PlatformIO segueix els
   `#include`, i això falla de dues maneres que ja han passat: `lib/luabind` no trobava `lauxlib.h`
   (el cercador no sap que `lua` és una llibreria fins que algú ho diu) i, quan el va trobar, els
   objectes de `lua` s'enllaçaven **abans** de qui els crida i l'enllaçador deia que no hi eren. La
   solució són dues línies de `lib/luabind/library.json`:

   ```json
   "dependencies": { "lua": "*", "pal": "*" },
   "build": { "flags": ["-Wall", "-Wextra", "-Werror"], "libArchive": false }
   ```

   Amb `libArchive` a `false`, `lua` i `luabind` entren a l'enllaç com a **objectes** i no com a
   arxius `.a`, i l'ordre deixa de tenir importància. `lib/lua` ho porta igual. No cal cap
   `-Ilib/lua/include` a `platformio.ini`: la dependència declarada ja el posa.
6. **Cap `#ifdef` de placa.** Quan dues bandes han de fer coses diferents, es fa amb una capçalera
   **amb el mateix nom i contingut diferent** a cada placa (`board/identity.h`, `board/impl.h`) i el
   camí d'inclusió de l'entorn. El preprocessador no decideix mai de quina placa és el codi, i per
   tant no hi ha cap branca morta que ningú no compila ni prova.

`src/main_idf.cpp` és l'entrada de debò de les vuit bandes (`app_main`, la posa la IDF) i `src/main.cpp` només existeix per al build
d'Arduino, que ja no hi és: queda com a stub. A l'emulador i a les proves, el `main()` és a `lib/hal_emulator/`.
## Com es compila

```
pio run -e emulator        # binari per al PC
pio test                   # proves natives (i `pio test -e test`, el que fa el CI)

# **Les vuit bandes** (0.190.171; la setena des de la 0.200.75 i la vuitena des de la 1.0.20): totes són ESP-IDF i el nom ho diu;
# les proves de flashejar les fa l'amo
pio run -e m5-atom-lite-idf       # el firmware de l'ATOM Lite
pio run -e m5-atom-lite-bluedroid-idf   # el mateix xip amb l'A2DP (speaker i tones)
pio run -e m5-atom-matrix-idf     # la placa del panell: 25 llums al mateix GPIO27
pio run -e esp32-devkit-idf       # el mínim: un ESP32 de DevKit, sense res a sobre
pio run -e ttgo-t-koala-idf       # la LilyGO T-Koala: WROVER-B, PSRAM mapejada, LED i SD
pio run -e m5-paper-idf           # la M5 Paper: 16 MB, PSRAM i el panell IT8951
pio run -e lilygo-t5s3-idf        # la T5 E-Paper S3 Pro: ESP32-S3 i el panell ED047TC1
pio run -e m5-timer-camera-f-idf  # la TimerCamera-F: ESP32, 4 MB, la càmera OV3660 i cap vidre (docs/47)

# **Cada placa són dues imatges**: l'app i el disc
pio run -e lilygo-t5s3-idf            # `.pio/build/lilygo-t5s3-idf/firmware.bin`
pio run -e lilygo-t5s3-idf -t buildfs # el disc; `littlefs.bin`, 305 fitxers i 49 apps (mesurat el 9/12)
pio run -e lilygo-t5s3-idf -t upload  # bootloader + taula + app
pio run -e lilygo-t5s3-idf -t uploadfs # el disc a 0x410000
```

`-e m5-atom`, `-e m5-paper`, `-e esp32-devkit`, `-e ttgo-t-koala` i `-e lilygo-t5s3` **no són cap entorn des de la 0.190.171**:
PlatformIO respon `UnknownEnv` i el que s'ha de dir és el mateix nom amb `-idf`.

**I la velocitat amb què es grava és la del fabricant: 921600** (0.190.90). La guia de LilyGO per a aquesta placa diu `Upload Speed:
921600` i `USB Mode: Hardware CDC and JTAG`, i el nostre projecte vell també hi gravava així; el que portàvem a
`boards/lilygo-t5s3-epaper-pro.json` era **460800**, i va ser on es va quedar el primer upload d'aquest entorn —`Changing baud rate to
460800` i tot seguit `No serial data received`, que és l'stub d'`esptool` perdent el port en el canvi—. Amb 921600 l'stub es queda, que
és com ho fa el fabricant. Si un upload falla igualment, la seva FAQ diu el mateix que la física d'aquesta placa: **BOOT premut, RST
prémer i deixar anar, i tornar a gravar** (docs/50).

**I el `sdkconfig` es toca al fitxer de defectes, i el generat mana** (0.190.99): `sdkconfig.defaults` és el que es llegeix **quan el
`sdkconfig.<entorn>` encara no existeix**, i `kconfgen` no torna a aplicar un defecte sobre un símbol que ja té valor al fitxer generat.
O sigui que afegir-hi una línia i compilar **no fa res** si el fitxer ja hi era —em va passar amb el flaix en QIO: el defecte hi era, el
build deia `[SUCCESS]` i la imatge seguia en DIO—. La manera de fer-ho és esborrar el generat i deixar que es refaci, perquè el fitxer és
del build i no del projecte (no és al git):

```
rm sdkconfig.lilygo-t5s3-idf && pio run -e lilygo-t5s3-idf
```

Després el que val és el que diu el generat (`grep FLASHMODE sdkconfig.lilygo-t5s3-idf`), i a la placa, la línia `SPI Mode` del
bootloader, que la escriu ell mateix (docs/50).

**I un símbol que val `y` de sèrie no s'apaga esborrant-ne la línia** (0.190.220, l'amo: *«et vaig demanar desactivar l'ANSI de la
configuració d'esp_idf… pots trobar-la i treure-ho?»*): `CONFIG_LOG_COLORS` —el color ANSI de les línies de la IDF i del seu
bootloader— té **`default "y"`** a `components/log/Kconfig` d'aquesta IDF, o sigui que la línia que el manté apagat és
`# CONFIG_LOG_COLORS is not set` i **treure-la el torna a encendre**. Les vuit bandes la tenen escrita a mà; `pal_esp32.cpp` porta un
`#error` si el símbol acaba definit, perquè el defecte de la Kconfig no és el que aquest projecte vol. I el que es mira per saber si
una imatge parla amb codis és el binari i no la configuració: `python3 -c "print(open('firmware.elf','rb').read().count(b'\x1b[0;'))"`
ha de dir **zero**. El que sí que hi ha a `firmware.elf` és `␛[A`, `␛[B`, `␛[3~` i companyia: són les tecles de cursor que el
**teclat de Bluetooth** envia a l'altre aparell, i treure-les seria trencar el teclat (docs/50).

**I no n'hi ha cap més** (l'amo: *«hi ha algun altre valor relacionat amb l'ansi?»*). Els quatre símbols que existeixen, i què és cadascun:

| Símbol | On | Valor aquí | Què és |
|---|---|---|---|
| `CONFIG_LOG_COLORS` | `components/log/Kconfig` (`default "y"`) | **`is not set`** a les vuit bandes | l'**únic** que pinta les línies de la IDF i del seu bootloader |
| `CONFIG_UNITY_ENABLE_COLOR` | `components/unity/Kconfig` (`default n`) | `is not set` | el color de les proves de Unity; no és al firmware (`UnityBegin` no hi és) |
| `CONFIG_FATFS_API_ENCODING_ANSI_OEM` | `components/fatfs/Kconfig` (una tria amb `UTF_8`) | **`y`** | **no és color**: és la **pàgina de codi** amb què l'API de la FAT llegeix i escriu els noms. Tocar-ho canvia com es diuen els fitxers del disc |
| `CONFIG_ARDUHAL_LOG_COLORS` | els frameworks Arduino | no existeix | el mateix símbol de l'Arduino, que aquest projecte ja no compila |

I el **segon que escriu codis de debò a la IDF** no és cap símbol: és `linenoise` (`components/console`), que fa `␛[6n`, `␛[2J` i colors de
sintaxi — i **no és al binari** (`linenoise` i `esp_console` hi surten zero cops), perquè aquest projecte té el seu propi shell i no enllaça
`esp_console`. El dia que algú hi afegeixi `esp_console`, els codis tornarien i no vindrien de cap `sdkconfig`. El que sí que **treu** codis és
`wpa_supplicant` (`utils/common.c`): quan un SSID en porta, els neteja abans de dir-lo.

**I la primera vegada, `pkg_resources`** (0.190.90): el constructor del framework d'ESP-IDF de la plataforma 6.5.0
importa `pkg_resources`, que el Python 3.14 de `~/.platformio/penv` ja no porta —`setuptools` no hi és— i la
compilació mor amb `ModuleNotFoundError` abans de començar. Es resol amb una línia i no és cap canvi del projecte:

```
~/.platformio/penv/bin/python -m pip install "setuptools==70.0.0"
```

**La versió és 70 i no la darrera, i és a propòsit** (0.190.90): a partir de la 78 el mateix `pkg_resources` ja escup
`UserWarning: pkg_resources is deprecated as an API` a **cada** compilació d'aquest entorn; a la 70 l'avís encara és un
`DeprecationWarning`, que Python no ensenya fora de `__main__`, o sigui que el build calla. Cap de les dues coses és del
projecte: és el constructor de la plataforma, i desapareixerà el dia que la plataforma porti un `espidf.py` que no demani
`pkg_resources` (docs/80).

Cap sessió automàtica no puja res a la placa. Compilar sí; flashejar, no.

**`pio test` sense `-e` corre a l'entorn de les proves** (0.179.56): `pio test` agafa `default_envs` quan no li
diuen res, i des de la 0.179.56 aquest valor és **`test`** —l'entorn que té el disc propi, les apps copiades
(`custom_apps_copied`) i `LUNOK_HOME_APP` buit—. Cada compilació d'aquest projecte diu el seu entorn (`pio run -e
emulator`, `-e m5-paper-idf`, …); l'única que no ho feia era la de les proves, i per això el valor per defecte és el
seu. `[env:emulator]` diu `test_ignore = *`: no és un entorn de proves i no en pot ser, perquè una compilació de
proves allà no enllaça el PAL i, sobretot, **escriu el binari de les suites al mateix `program`** que hom executa
per mirar el vidre —el 13/11 va quedar-hi un binari de proves que contestava `43 Tests 0 Failures`, i `pio run -e
emulator` deia que estava al dia—. Si alguna vegada es torna a veure això: `rm .pio/build/emulator/program` i
`pio run -e emulator`.

**Un emulador sense vidre, per veure què arrenca una placa sense pantalla** (0.179.9): les cinc plaques sense
pantalla compilen el sistema sense la pàgina, el lector, les cares ni `epub`/`ttf`/`img`, i el PC és l'única manera de
veure aquella arrencada sense gravar un xip. La identitat de l'emulador és la de sempre (`LUNOK_GLASS 1`) i el valor es
pot donar des de fora:

```
PLATFORMIO_BUILD_FLAGS=-DLUNOK_GLASS=0 pio run -e emulator
./.pio/build/emulator/program --board m5stack-atom --no-gui --no-delay --no-touch
```

El binari que en surt és el del PC i **sobreescriu el de sempre**: després, `pio run -e emulator` el torna a fer amb
vidre, o `pio test -e test` recompila el que calgui. El que s'hi ha de veure és `[I][UI] no glass on this board: no page,
no reader and no faces` a l'arrencada, `splash` contestant `no glass on this board`, un `lua` que funciona i una app que
comença i diu que no hi ha pàgina (docs/50, docs/85).

**Una sola prova, per buscar-ne una de vermella** (0.152.5): la suite sencera
dura un minut, i caçar un cas vermell demanava un minut per pregunta. Unity no té
cap filtre, així que `main` de `test/test_apps/test_main.cpp` substitueix el seu
`RUN_TEST` per un que mira l'entorn abans de córrer el cas:

```
LUNOK_TEST=test_the_shelf_has_a_foot_of_its_own pio test -e test --filter test_apps
```

Sense la variable corren tots els casos com sempre, i el resum compta els que han
 corregut (un cas saltat no compta ni com a verd ni com a vermell). El nom és el
de la funció, tal com el llista el resum del `RUN_TEST`.

## El CI

`.github/workflows/ci.yml` passa a cada push i a cada pull request:

- la **llei 10**: `tools/check_version.py` recorre els commits del push o de la pull request i refusa
  el que canvia fitxers sense pujar `kernel::kVersion`; els dos commits de 0.88.2 que se'n van escapar
  són el motiu (docs/80). **I des de la 0.186.0 mira també les carpetes**: el commit que toca
  `apps/<id>/` ha de pujar el `version` del seu manifest i el que toca `lib/<nom>/` el del seu
  `library.json`, perquè «tot ha de pujar de versió si és modificat» (l'amo, 14/11). El commit
  `ff66590` tocava sis llibreries sense pujar-ne cap, i és el que el comprovador nou va trobar el
  primer dia; la tasca `lunokOS: check versions` fa les dues comprovacions (el rang de commits i el
  `libs.txt` del About) abans de fer el commit (docs/40, docs/45);
- **el disc i els manifests, dits abans de compilar** (1.0.12): `tools/gen_index.py` i
  `tools/check_permissions.py` són scripts `pre:` de cada entorn, i per això un `apps/index.txt` que no és
  el que els manifests diuen —o una app que fa servir una taula i no la declara— sortia com un vermell dins del
  primer `pio run`, barrejat amb el compilador i després de la baixada de l'eina. El CI els corre sols, al
  començament, i la tasca `lunokOS: check versions` fa el mateix abans d'un commit (docs/40, docs/80);
- la passada de **clang amb `-Wunreachable-code`** sobre el nucli, `luabind` i les llibreries pròpies; és
  l'única que veu el codi que GCC deixa passar, perquè a GCC `-Wunreachable-code` és un no-op (els dos
  `meter::Scope` morts que es van arreglar a 0.89.1 hi van viure, docs/30). **Els directoris d'include es
  dedueixen de `lib/*/include`** (0.177.2) i no són una llista escrita a mà: la que hi havia es va quedar
  abans del lector, `kernel/ui.h` va començar a demanar `epub/page.h` i **cada push va fallar aquí** amb
  `fatal error: 'epub/page.h' file not found` durant quaranta commits. **I els fitxers també es dedueixen de
  `lib/*/src/*.cpp`** (0.177.3) per la mateixa raó: la llista escrita a mà s'havia quedat a deu llibreries i
  `epub`, `zip` i `hal` —tres que l'amfitrió compila— no les mirava ningú, que és exactament la trampa que ja
  havia passat amb els directoris. El que es deixa fora és la regla del `lib_ignore` de l'emulador —les
  identitats de placa i les meitats d'ESP32, que no són cosa de l'amfitrió— i **Lua, perquè és C**: el pas fa
  `clang++` i l'intèrpret com a C++ no és el mateix programa — **i el HAL de la setena placa tampoc, que això es va dir abans
  que fos veritat** (0.200.53): `lib/hal_t5s3` va arribar amb el seu propi HAL (0.190.29), que obre `esp32/i2c.h`,
  `driver/gpio.h` i `Arduino.h`, i **no era a cap de les dues llistes**; aquesta pàgina deia des de la 0.190.61 que sí, però
  el fitxer del workflow no en tenia cap línia (`git log -S hal_t5s3 -- .github/workflows/ci.yml` no dona res), o sigui que el
  pas era **vermell a cada push des de la setena banda**: set `fatal error: file not found` que no deien res del codi. Ara hi
  és, als dos llocs, i el que una meitat de placa necessita és el compilador de l'ESP-IDF, que és un `pio run`;
- les **856 proves natives** (`pio test -e test`), i **cap de vermella** (0.179.16: comptades l'11/11 en 3 min 17 s, el 16/11 en 6 min 9 s, el 17/11 en 6 min 25 s, el 18/11 en 5 min 49 s, el 19/11 en 6 min 35 s i el 20/11 en 6 min 36 s; **el 3/12 en 8 min 35 s, les 849 i cap de vermella**, i **el 5/12 en 8 min 27 s, les 856 i cap de vermella** —les set de més són la graella d'icones amb el títol partit (`test_ui`), el mapa de RAM de `stats` i `sys.heap()` (`test_luabind`), i **el cartell del reinici en silenci**, que ha de ser un quadre al mig i no un rentat de la pàgina que la persona tenia davant (`test_shell`, 5/12)—): les dotze de la 0.169.0 eren quatre
  errors del codi i vuit casos que havien envellit, i la caiguda d'`test_book` amagava quaranta-nou casos d'`test_apps`
  que no s'havien executat mai (docs/75, docs/90, `kernel/version.h`). **El 9/12 en són 870 i n'hi havia sis de vermelles**, i això que
  aquesta línia no diu «cap de vermella» si no ho són: l'`about` concatenava `sys.name` com si fos una cadena però des de la
  1.1.0 és una funció (`sys.name()`), i el seu cas **es penjava** en lloc de fallar —la pàgina de l'error espera el seu
  `Dismiss` sense temps límit i la suite no arribava mai al final—; els altres cinc eren tres de la càmera i del servei web a
  la banda de les proves, un del torn d'un bucle llarg i un del pany (docs/30, docs/40, docs/47). **Les sis eren codi que
  deia una cosa i feia una altra, i el mateix 9/12, després d'arreglar-les, la suite fa 870 i cap de vermella en 8 min 25 s**:
  - `sys.name()` a l'`about` i a `luaperf`, que el llegien com un valor (dues apps, i la versió de cadascuna pujada);
  - **l'emulador pregunta la placa cada cop**: `camera.cpp`, `web.cpp` i `mdns.cpp` desaven la primera resposta del HAL en un
    `static` i, com que la suite canvia de model entre dos casos, la TimerCamera es quedava sense taula `camera` perquè un cas
    anterior l'havia demanada essent l'ATOM;
  - **el model de la placa, i no una línia fixa, diu si hi ha tecla**: `caps` deia `input` a totes les bandes de l'emulador i la
    TimerCamera i el T-Koala no tenen cap tecla que el HAL llegeixi, i `input()` tornava un `FakeInput` on la placa torna `nullptr`;
  - **les tres ESC d'una app que no llegeix el consola**: les que tanquen una app que ha deixat d'escoltar es van perdre el dia
    que una línia que ningú llegeix va passar a ser del shell (la 1.1.20), i l'app que més les necessita és exactament la que no
    demana cap línia (un bucle de cinc milions de passos);
  - **el pany i la pàgina de casa**: l'ordre del `home` que l'arrencada deixa a la cua es portava a terme **després** que el pany
    hagués pres el vidre, o sigui que el llançador li passava per damunt; `start_the_home_page` no arrenca res amb el pany posat.
  Tres casos de la suite també deien coses que el codi no fa —la frase del `run` quan l'app no nomena la placa, un espai davant
  de `port`, i una cel·la que aquell run no havia posat— i s'han ajustat a la norma de docs/40 i docs/85 (docs/30, docs/47).
  Les quatre de la 0.171.0 són les dues portes
  noves (`test_luabind`) i la pàgina de l'esborrador amb targeta i sense (`test_apps`), la de la 0.171.1 és el volum
  que s'omple, es buida i segueix essent un volum (`test_disk`), la de la 0.173.0 és la cara de les tecles del rellotge
  (`test_font`), les dues de la 0.173.1 són la targeta que pren el recorregut i el focus que torna —on es van trobar dos
  errors del sistema— i la carpeta feta amb els pares que necessita (`test_apps`), i la de la 0.173.2 és la targeta que
  marxa i deixa la pàgina com era, comptada píxel a píxel, amb la cantonada arrodonida i amb el que l'app va pintar a mà
  (`test_apps`, i la regla de la composició a `test_ui`), i les dues de la 0.173.3 són aquella mateixa targeta sobre una
  pàgina que **té `on_draw`**: el forat que queda és de l'app —sense cap rentada de paper i amb una sola regió de tinta en
  comptes de dues— i el dibuix de la vista el torna a pintar tallat en aquell requadre (`test_ui` i `test_apps`), i la de
  la 0.174.0 és **`net.ntp` contestant a una app** i no només a la consola (`test_luabind`, que falla sense l'arranjament),
  amb el cas de la pàgina de la zona horària passejant el dial pels seus tres controls i prement-los —el segon és la casella
  de l'horari d'estiu (0.179.50), que mou la banda i el número que es desa— (`test_apps`), i
  les dues de la 0.174.1 són **la porta de `/fonts`** amb els dos discs i la marca de la còpia de la targeta (`test_apps`)
  i **el visor obrint els quatre formats** que el nucli llegeix, amb un dit en una fila i la tornada pel botó
  (`test_apps`), i la de la 0.174.2 és **el peu d'una llista essent el paginador del sistema** —la bola de la pàgina
  que es llegeix és un disc, les altres una anella i el peu cau sota l'última fila— (`test_ui`, que és vermella amb el
  codi de la 0.174.1), i la de la 0.177.3 és **el que costa moure l'anella d'una graella**: dues cel·les i no la pàgina,
  comptat en regions de tinta i en píxels del quadre, amb dos píxels de testimoni a les cel·les que l'anella no travessa
  (`test_ui`), i la de la 0.177.4 és **el que costa un pas del dial a l'escriptori**: 277 968 píxels en nou pintats abans
  i 184 500 en quatre després, amb el compte de les línies `paint` de la consola i el rebuig de la banda de dues files
  (`test_apps`, que és vermella amb l'ajuntament de la primera versió), i les dues de la 0.178.0 són **la caixa girada**
  —el 0 es torna 15, el 5 es torna 10, el que el control deu es respecta i dues vegades és una vegada— (`test_ui`) i **la
  icona d'una cel·la girant-se amb la cel·la**, comptada en píxels de la pàgina: tinta quan el dial hi és i paper quan
  marxa, i vermella si el fill no sent sobre quina cara dibuixa (`test_apps`), i les tres de la 0.179.11 són **el
  cursor d'una graella de cel·les del nucli que costa la cel·la i no la pàgina** —10 200 píxels contra els 90 000 d'una
  rentada sencera, i vermella amb el defecte tornat a posar—, **el camp que una app no ha escrit mai i que llegeix amb
  el valor per defecte** en comptes de `nil` i **una caixa que s'ajunta i s'empassa les peces que cobreix** (una sola
  regió de `10,10,10,21` en comptes de tres; `test_apps` i `test_ui`), i les dues de la 0.179.15 i la 0.179.16 són
  **un pla del vidre que es pinta tal com és** —els bytes del fitxer són els píxels de la pàgina, un pla d'una altra
  mida es refusa i `.e4` guanya sobre el `.bmp` del mateix moment; `test_apps`— i **`panel` responent on comença un
  pintat parcial**, amb el canvi i la seva negativa (`test_shell`), i la de la 0.179.16 que tanca el recompte és **el
  joc de les fitxes executat de debò**: l'app del repositori copiada al disc de la suite, el tauler de setze caselles
  llegit de la consola, un dit que tremola que no mou res, un lliscament que mou el tauler i fa créixer la suma, i la
  partida que torna quan l'app es tanca i s'obre —**la tecla New no la toca**, perquè el dit que aquesta suite sap fer
  no arriba al gest `tap` de l'app— (`test_apps`). **Mesurades l'11/11: 591 casos verds en 3 min 17 s** (106 de
  `test_ui` i 211 de `test_apps`). **Mesurades el 16/11: 710 en 6 min 9 s, el 17/11 en són 731 en 6 min 25 s i el 18/11 en són
  732 en 5 min 49 s**, amb els casos que van sortir del repàs dels
  vint-i-set commits —les dues proves que havien envellit, que escriuen al disc de la suite i el deixaven brut per a la
  de després (docs/45)— i els de la `Battery`: el gràfic del sistema a `test_ui` i dues d'app a `test_apps`, una mostra
  presa per la pàgina i una altra per una **finestra d'alarma**, amb l'app tancada (0.189.144 i 0.189.145); i les tres de
  la 0.189.172 són **el punt d'un dia que té alguna cosa al calendari**, en tinta i en paper quan la cel·la és la triada
  (`test_ui`), **la mateixa promesa trobada a la cua** —el període i el payload en una que es repeteix, l'instant al segon en
  una d'un sol cop— (`test_alarms`) i **la resposta de dues puntes d'`alarm.at`** amb la recepta d'esborrar i tornar a
  demanar (`test_luabind`); i les dues del 18/11 són **la finestra d'alarma que aparta la pàgina del davant i la torna amb el
  seu `state`** (`test_apps`, verda només des de la 0.189.175: abans la finestra es refusava amb una pàgina al vidre) i **la
  tornada d'un son profund, que no esborra el `state` de les pàgines** (`test_apps`, verda només des de la 0.189.176), i **les tres
  arrencades** —nova, reinici i son— que el nucli diu abans de pintar res (`test_apps`, 0.189.180) i **un sol cursor per vista**
  —dues caixes, el focus en una i el bloc només a la del focus— (`test_apps`, 0.189.181), i la del 19/11 és **una alarma més a
  prop que la baixada i una arrencada**: la placa no dorm i el rellotge monotònic no salta (`test_apps`), i **una consola que no
  veu la seva línia diu que sí de seguida**, que és el valor per defecte de la porta nova (`test_pal`, 0.190.21), i la de la
  **0.200.53** és **cada guió de cada app del repositori, compilat**: la suite només arrenca les apps que un cas sap conduir
  (el `files`, el `tetris`, el `holder`…), i la resta —el temps, el Jellyfin, el Moonlight, el GPS, el LoRa, la pintura— no
  s'analitzava enlloc abans d'arribar a la placa, o sigui que un `end` que falta en una d'elles era un vermell que es veia al
  vidre i no aquí. El cas fa la pregunta que es fa el nucli abans d'arrencar-ne una, **compilar el tros i no executar-ne ni una
  línia** (`luabind::compiles`, la porta que la 0.200.53 afegeix per a qui no té cap app per arrencar), i comprova que el
  comprovador sàpiga dir que no amb un tros amb un forat (`test_apps`);
- **el reinici en silenci d'una ràdio, en l'emulador** (0.200.70): the board that runs out of memory for a radio starts again without
  touching the glass, tries the same radio once more and brings the page and its `state` back, i això no ho pot veure cap prova unitària
  perquè el camí sencer és un reinici de debò. El pas fa **tres tirades** —el Paper amb `--wifi-nomem` (el cartell, la pàgina que torna i
  l'estat llegit del disc), l'ATOM amb `--bt-nomem` (el mateix sense vidre) i el Paper amb `--nomem-always` (que no es pot aixecar i que
  **no hi ha un segon reinici**)— i refusa si falta qualsevol de les frases o si una tirada s'ha reiniciat més d'un cop (docs/75, docs/85);
- les **nou bandes**: `emulator` (amb SDL2, perquè també es compili la finestra) i les **set plaques** —`m5-atom-lite-idf`,
  `m5-atom-lite-bluedroid-idf`, `m5-atom-matrix-idf`, `m5-paper-idf`, `esp32-devkit-idf`, `ttgo-t-koala-idf` i
  `lilygo-t5s3-idf`— més les proves, que són l'entorn per defecte. **Els noms dels entorns són els de les plaques**, amb
  guions i no amb espais, i és el nom sencer el que va a `-e`: `pio run -e m5-paper-idf`. **Les set de placa les compila el
  CI** (0.177.3, i des de la 0.190.171 amb els noms d'IDF): `ttgo-t-koala` no hi era, i una placa fora del job és una placa
  que pot deixar de compilar sense cap vermell enlloc — la darrera va arribar el 19/11 i és la primera **que no és un
  ESP32-D0WDQ6**: l'ESP32-S3 té els seus propis caps de PSRAM, d'SPI i de despertar, i un canvi que compila a les altres
  cinc pot no compilar-hi (docs/50). **I la setena és la de Bluedroid** (0.200.75), que és l'única que compila l'A2DP
  sencer: `bluetooth.cpp` té una branca de NimBLE que la resta de bandes no veuen i `a2dp.cpp` té la seva, o sigui que
  una pila sense el seu pas al CI és una banda que pot deixar de compilar en silenci (docs/50, docs/75).

El CI **no flasheja cap placa ni pren cap mesura de camp**: això continua sent d'una persona (docs/95).

## Què s'ha de posar a la placa (31/10)

A la flash del Paper hi van **dues coses diferents**, i una ordre no fa l'altra:

| Què | Ordre | On va |
|---|---|---|
| El firmware | `pio run -e m5-paper-idf -t upload` | la partició `app0`, 4 MB (`partitions_16mb.csv`) |
| El disc: els `res/` del sistema | `pio run -e m5-paper-idf -t uploadfs` | la partició `littlefs`, 11,9 MB, amb el contingut de `build/disk/m5-paper-idf` (**el sistema sol**: `res/`, `http/` i `data/`, **16 fitxers i 130 217 B** mesurats el 8/11) |

**`uploadfs` reescriu la partició sencera, i el que no és a la imatge s'hi perd.** El disc que escriu surt de `build/disk/<entorn>`, i el `data/` d'aquella imatge és el del sistema (el disc buit del repositori) i no el que la placa hi té: el registre de la bateria, les marques del rellotge, els events de l'agenda i les mostres del temps **desapareixien amb cada `uploadfs`** (trobat per l'amo el 18/11: *«perqué es perden les dades d'historic de Battery i TimeClock al pujar un firmware nou?»*). Des de la 0.190.8 **`/data` segueix el disc preferit** —`cfg auto|sd|littlefs`, la fila *Preferred disk* de la pestanya Disk— i amb `auto`, que és el de sèrie, `/data` és a la targeta quan n'hi ha una al slot: llavors cap flaix no la toca, perquè `uploadfs` és de la flash i la targeta és una altra unitat. `mounts` diu la unitat de la fila `/data` i `cfg` sense arguments ho diu amb paraules; **`cfg littlefs` la torna al flaix** i a partir d'aquí cada `uploadfs` s'endú el que hi hagi. La NVS (les alarmes i les claus de `cfg`) és una partició a part i no la toca cap de les dues ordres.

- **La imatge d'una placa no porta apps** (0.118.3, l'amo: *«cap placa ha de contenir apps al littlefs al
  flashejar»*): el disc de cada entorn el munta `tools/make_disk.py` a **`build/disk/<entorn>`** amb el `data/`
  del sistema i res més. **Dues excepcions, i des de la 0.190.80**: la Paper, que des de la 0.179.16 diu
  `custom_apps_in_disk = yes`, i el **T5S3**, que també —la seva imatge és la mateixa que la del Paper i per la
  mateixa regla, perquè el seu vidre ja pinta i una placa amb pàgina i targeta vol el llançador i les apps—, o
  sigui que les dues **porten totes les que nomenen la família `esp32`** —**18 apps, 80 fitxers i 847 997 B** mesurats el 16/11,
  amb la `battery` ja dins— en lloc de la llista escrita de deu. Un build que en vulgui portar les demana al seu
  `platformio.ini` —`custom_apps = id1,id2` per a una llista exacta, o `custom_apps_in_disk = yes` per a les que
  nomenen la placa per l'id o per la família `esp32`, que és la regla amb què el nucli refusa una app al `run`— i
  llavors cada app del disc és **un enllaç** a la seva carpeta d'`apps/` (l'entorn `test` les copia, perquè les seves
  proves escriuen al disc). El detall és a docs/70, «Com afegir apps a la imatge del disc».
- **L'emulador sí que les porta totes** (8/11, l'amo: *«afegeix totes les apps a l'emulador»*): l'entorn
  `emulator` diu `custom_apps_in_disk = yes` i, com que l'emulador no té placa, el filtre de `make_disk` les
  hi deixa passar totes —**19 apps, 84 fitxers, 880 939 B** mesurats el 16/11— i les posa **enllaçades**, o
  sigui que l'emulador llegeix el que hi ha a `apps/` i no una còpia. Fins a l'8/11 en portava una, el llançador, i
  `apps` en un emulador acabat de fer deia `no apps`; ara diu dinou noms i la graella del llançador té dinou cel·les.
  Provar una app instal·lada continua sent el que fa la placa quan el disc que es llegeix és el d'una placa
  (`--flash build/disk/m5-paper-idf`, i llavors `repo install <app>` o `--sd`, docs/70, docs/85).
- **I la targeta no la toca** (11/11, l'amo: *«treu les apps del SD per ara»*): entre el 10/11 i l'11/11 el mateix
  `make_disk` tenia una segona feina quan l'entorn deia `custom_card_apps = emulator/sd` —un enllaç per app dins de
  `emulator/sd/apps`—, i **s'ha tret**: una targeta és d'algú i el que hi hagi és el que hi ha, com la d'una placa.
  L'emulador porta les apps al disc de la flash (`custom_apps_in_disk = yes`), i això és el que fa que `apps` en tregui
  **onze noms i no vint-i-dos** i que el llançador tingui deu cel·les i no vint-i-una en dues pàgines (docs/70,
  docs/85). L'opció `custom_apps_copied` de l'entorn `test` no té res a veure i es queda.
- **Si un build en demana massa, ho diu i no perd fitxers en silenci.** `make_disk` munta la imatge amb
  `mklittlefs` —la mateixa partició de la taula, pàgina de `0x100` i bloc de `0x1000`— i, si l'eina deixa
  fitxers fora, **refusa l'ordre** `-t buildfs`/`-t uploadfs` en comptes d'escriure una imatge curta que
  PlatformIO donaria per bona (el guard és `check_it_fits`, a `tools/make_disk.py`). A cada build la línia ho
  diu i el número és la mesura: `the tool takes every one of the N files in P B of partition, so it fits`, o
  **`this disk does not fit`** amb quants en queden fora i quins noms.
  **El que hi ha avui, mesurat l'11/11**: `apps/` són **51 fitxers i 398 951 B**, i el `data/` del sistema
  **29 fitxers i 1 892 888 B** (el que el repositori porta; `data/data/` és estat d'una app i no és al git; els nou
  fitxers de més que el 10/11 són les vuit cares de l'OFL i la seva llicència, 217 083 B, docs/30). **El disc no és la suma** i la seva mida la diu `make_disk` a cada build: l'11/11 va
  escriure *`build/disk/emulator is 2296267 B in 82 files, 11 apps, linked to apps/`* i *`build/disk/m5-paper is
  2294790 B in 80 files, 11 apps, linked to apps/`*, i les dues imatges hi caben (la Paper, en la partició de
  12 451 840 B). **A les cinc plaques de 4 MB no hi cap**: sense cap app, `build/disk/m5-atom` fa **1 892 888 B en
  29 fitxers** i la partició de `partitions.csv` és de **1 441 792 B**, o sigui que `-t buildfs` s'hi atura mentre els
  tres bitmaps de splash (`data/res/splash`, 1 558 434 B dels tres i 1 595 456 B la carpeta) siguin a `data/` (docs/70). La xifra que hi havia aquí —*148 fitxers i 418 720 B per a «tot `apps/`»*, i la imatge deixant
  dos fitxers fora— **no és d'aquest arbre** (`git ls-tree -r apps` en dona 37 el 9/11) i s'ha retirat: el que queda
  d'aquella mesura és el guard, que és cert, i no els números. La raó per la qual cap placa no en porta no és
  la mida sinó la decisió de l'amo i el fet que una imatge amb apps es queda vella (docs/70).

- **Una placa flashejada amb la imatge del sistema no té cap app**: `apps` surt buit, `run reader` diu que no
  la troba, i això no és cap error del sistema. Les apps hi arriben amb `repo install <id>` o amb una targeta
  (docs/40). El `data/` del sistema sí que s'hi ha de pujar quan canvia: `res/`, els tipus de lletra de la
  barra i el teixit de la splash viatgen aquí.
- **No cal posar res a la targeta SD**: el slot és una targeta i prou. Si n'hi ha una, `/sd` apareix i
  `cfg auto` hi desa els ajustos; cap fitxer és obligatori.
- **`emulator/littlefs` no es puja mai**: és la còpia privada d'un emulador que demana `--flash
  emulator/littlefs`; el disc de l'emulador, per defecte, és `build/disk/emulator` (docs/85).
- El nom d'un fitxer de `data/` o d'`apps/` no pot passar de 32 caràcters: `tools/check_fs_names.py` ho converteix
  en un build fallit en lloc de deixar que la imatge el perdi en silenci (docs/70).
- **Una app diu els permisos que fa servir** (1.0.0): `tools/check_permissions.py` llegeix el codi de cada app
  —sense comentaris ni cadenes— i refusa el manifest que no les diu. Sense aquest control, una app que demana `ui` i no
  `sys` no es veu fins que la pàgina peta amb un `nil`, i una que en demana una de més paga memòria per res (docs/40).
- Per saber que tot hi és, després de flashejar: `version` (la versió i la placa), `caps` (**16 de
  19** al Paper amb targeta i bateria, o **17** si el terminal contesta ANSI), `mem` (els tres números
  de la memòria extra), `mounts` (fins a
  nou files, amb `/rtc` i `/fram`) i `apps` (les apps del disc). I una taula de 60 000 enters des de `lua`,
  que és la meitat que falta de la mesura E-4 de `docs/95`.

## La versió: X.Y.Z, i puja a cada canvi (31/10)

La versió és **`kernel::kVersion`** (`lib/kernel/include/kernel/version.h`) i surt al banner de cada
arrencada, a `version` i a `app.version`. La regla és del propietari del projecte, i no és opcional:

| Dígit | Quan puja | Exemples |
|---|---|---|
| **Z** (pedaç) | una correcció, un número que s'ha mesurat, un document que deia una cosa falsa | un marge que era un minut curt, el drift que comptava l'arrencada, `docs/70` que deia que `/fram` no hi era |
| **Y** (menor) | una cosa **nova** que una persona o una app pot fer servir | una crida de Lua, un comandament del prompt (`poweroff`), una peça de maquinari conduïda (la FRAM, la PSRAM), `run <id> [path | -switch ...]` |
| **X** (major) | una **reescriptura de debò**, d'aquelles que fan que una app que anava s'hagi de tornar a mirar | canviar el model d'apps o el contracte de Lua d'una manera que trenca |

- **Cada canvi puja un dels tres, i el número puja al mateix commit que el canvi.** Un torn que toca
  codi i no toca `kVersion` és un torn a mitges.
- Si un torn fa diverses coses, mana la **més gran**: dues crides noves i un pedaç són un **Y**.
- **`version.h` és el número i no un historial** (l'amo: *«version.h no es un lloc per deixar historial de
  canvis. Treu-ho tot»*): el fitxer té la guarda, el nom de l'espai i `kVersion`, i prou. **El que va
  canviar ho diu el commit que ho va canviar** —el missatge i el diff— i els documents que el descriuen;
  una llista de canvis dins d'una capçalera és un segon lloc que s'ha de mantenir i que ningú llegeix
  quan busca per què una cosa és com és.
- **`app.version` no és aquesta**: és la de cada app i la puja qui l'escriu (docs/40).
- **La sèrie `0.200` es va quedar curta, i la 1.0.0 ho arregla** (l'amo: *«com pot ser que el kernel continui en versió 200 si
  hem canviat totalment la càrrega de les apps?»*). Els permisos de cada app **trenquen el contracte del manifest**: una app que
  no diu quines taules vol es queda sense cap taula, o sigui que una app que anava **s'ha de tornar a mirar**. Això és la **X**
  de la taula de dalt i no un pedaç de la sèrie, i per això la versió passa de `0.200.80` a **`1.0.0`**. Des d'aquí, una taula o
  una comanda nova és una **Y**, i una mesura o una frase que deia una cosa falsa és una **Z**: el número que puja ho diu el
  tipus de canvi i no quantes línies té el diff.

## Què és una prova aquí

Cinc nivells, i cada cosa va al seu:

| Nivell | On | Què comprova |
|---|---|---|
| **Unitat** | `test/test_json/` | Resolució de camins, muntatges, llistat de `/`, analitzador JSON |
| **Unitat** | `test/test_alarms/` | La cua d'alarmes: ordre, repeticions, perdudes i la còpia a la NVS |
| **Unitat** | `test/test_qr/` | El símbol llegit de tornada com el llegiria un escàner: BCH, desmàscara i Reed-Solomon |
| **Unitat** | `test/test_led/` | El motor dels efectes: els cinc efectes com a funció del temps, les dues capes, la interrupció pel sistema (desar, pintar, restaurar i avisar `on_light`) i el sostre de brillantor de la placa |
| **Unitat** | `test/test_orientation/` | El gir: les quatre cantonades del Paper, el quart de volta i que encadenar un gir en el mateix objecte no llegeixi la seva pròpia sortida |
| **Unitat** | `test/test_line_editor/` | El cursor d'una línia: una lletra al mig, el retrocés que se l'emporta, inici/final, i **l'historial**: vuit ordres, la que s'estava escrivint que torna en passar de la més nova, i ni les línies buides ni la repetició immediata no hi entren |
| **Unitat** | `test/test_ui/` | La capa de controls contra el vidre de l'emulador: la vista i el canvas, els danys amb la seva qualitat, el rectangle que comença en un píxel senar, la llista de vuit que s'omple, la composició **fills primer**, els controls **sense vista** (pinten al primer canvas que els conté, tallats al seu marc), el redibuix tallat a la caixa que el control deu, el forat que deixa un fill que es mou, la neteja abans d'alliberar amb **un sol rectangle per subarbre**, el **marc i la generació** que fan que un objecte mort respongui `E_INVAL`, el **model de la tinta** (el rastre d'un `du`, la neteja d'un `gc16`, el temps de cada qualitat, el parpelleig d'`a2` en tres moments i el preu del bus que quadra amb els 1 985 ms de la placa l'1/11) i **la finestra** (el color calent dels setze nivells i el pas a píxel amb escala), i **quina placa té vidre**: el model diu que la Paper en té i que els ATOM no, i una opció no dona pantalla a una placa que no en té, i **el camí de tornada del píxel de la finestra al píxel de la pàgina** (el centre del bloc d'escala i la vora per a un punter fora), i **la tira de les tecles** (la columna és pujar/centre/baixar, la seva geometria —96 d'ample, botons de 80 × 54 centrats— i que un clic al buit no prem cap tecla), i **els controls**: el retall d'UILabel, i el marc d'UIButton amb la vora premuda, el fill tallat al botó i el fill que es torna a dibuixar quan el marc canvia, i **UICheckbox** (la caixa amb el tick d'un color propi, el forat de premut i l'anell del focus fora de la caixa) |
| **Unitat** | `test/test_touch/` | El panell de la Paper a l'emulador: **què costa una lectura** (400 µs sense dit des de 0.174.4, 1 830 amb un i 2 550 amb dos, i el probe de 186 bytes de l'arrencada), **un marc per escombrat** —la segona lectura de la mateixa finestra diu que no hi ha ningú—, la configuració d'aquesta unitat (dos dits, mides 28 i 30, el punt fora del marc refusat), el dit que se'n va, el **xip més lent que el torn** (40 ms contra 20: la meitat de les lectures diuen ningú), i un dit que acaba en un gest `long` amb les coordenades de la vista (100,200 del vidre són 100,152 de la vista) |
| **Unitat** | `test/test_battery/` | La bateria: la **corba en els dos sentits** (4 200 mV plena, 3 300 buida, cada fila torna com va anar-hi, i el voltatge només puja amb la càrrega), la **bateria de la màquina** llegida d'uns fitxers del nucli (63 %, carregant o no, i un `150` que no és cap bateria), la **cel·la prestada** (el 100 % són 4 200 mV, el 63 % són 3 847, i una màquina sense bateria deixa la cel·la al **càrrec nominal, 3 700 mV**, perquè un Paper sempre en té), i que **preguntar el gauge pagui l'ADC** (400 µs) i no el pagui amb els temps apagats |
| **Unitat** | `test/test_font/` | El tipus de lletra portable: un fitxer de text que es converteix en una cara (la mida, el forat, els codis en ordre i cada `#` on toca), **l'amplada d'una línia** amb l'escala i sense forat al final, els glifs **com a tirades de píxels** tallades a la caixa del label, i cada manera que un fitxer deixa de ser una cara amb el seu motiu. I **el BDF**: les files hexadecimals cap al mateix bloc de setze per setze (amb dues bytes per fila quan el glif passa de vuit columnes), el `COMMENT` i les propietats que no diuen res, `ENCODING -1 <n>`, les seves maneres de dir que no, i que el **sniffer** (`font::load_any`) triï el lector pel que diu el fitxer i salti els comentaris de davant. I **el PCF**, amb el fitxer de debò que `bdftopcf` va escriure a partir del BDF de l'app: surt **el mateix bloc, byte a byte**, i un directori tallat, una taula fora del fitxer, els bits al revés, una codificació de dos bytes o un codi que apunta més enllà dels glifs es refusen. I **les marques del rellotge de fitxatge** (0.173.0): la cara que l'app embarca —sis glifs, 1 792 unitats de cos—, l'amplada dels cinc codis que escriu al nivell que dibuixa, la tinta de cada figura mesurada amb `ttf::render`, i que un codi sis i un salt de línia segueixen sent un forat |
| **Unitat** | `test/test_inflate/` | El deflate llegit de tornada: un stream comprimit pel zlib de debò —bloc dinàmic i bloc fix— torna com era, els **dos checksums** dels contenidors (Adler-32 del zlib i CRC-32 del zip) amb els valors que tothom cita, i el que **no és un stream** es refusa amb el seu motiu: un stream tallat, un quart tipus de bloc que no existeix, una longitud que no concorda amb el seu complement, una sortida que no hi cap, un diccionari preestablert, i un punter nul, que no és el mateix cas que un buffer buit |
| **Unitat** | `test/test_ttf/` | Els contorns d'un TrueType: el que la font diu de si mateixa (64 unitats de cos, set glifs, l'ascendent), el codi que troba el seu glif pel `cmap` i el que no hi és, el **pas del glif** en píxels i a qualsevol mida, i el dibuix: **la `A` a vuit píxels surt amb les vuit files del `font-bdf`**, columna a columna, i a setze és el doble amb la caixa de tinta que li toca. Es refusen un fitxer que no és cap font, un `OTTO` (CFF), un directori tallat, una taula fora del fitxer i un glif que no cap al bloc |
| **Unitat** | `test/test_crypto/` | **L'aritmètica d'un secret contra la seva pròpia norma** (0.190.258): SHA-256 amb FIPS 180-4 apèndix B —`abc`, el missatge buit i dos blocs exactes— i **el milió de `a` donats byte a byte** (B.3), que és l'única cosa que prova la meitat del corrent; HMAC-SHA256 amb els casos 1, 2 i 6 del RFC 4231 —el 6 és la clau de 131 bytes, que és la branca que xifra la clau primer—; PBKDF2 amb els quatre preus del RFC 7914 i **els seixanta-quatre bytes d'una casa**, que caminen el segon bloc del mateix `i`; ChaCha20 amb el keystream del RFC 8439 §2.3.2 i la frase del protector solar de §2.4.2 (la que enxampa l'extrem petità de ChaCha20 contra l'extrem gran de SHA-256); i **les dues propietats sobre les quals descansa el vault**: un bloc torna amb la seva clau, un byte canviat es refusa, una clau equivocada també, i dos segells del mateix text són dos blocs perquè el nonce és nou |
| **Unitat** | `test/test_disk/` | El disc de l'emulador, dispositiu per dispositiu: la **taula** de `emu/disk.h` (blocs de 4 KB i 819 µs de flash, 45 ms d'esborrat, 512 B i 410 µs de targeta, **90 µs per byte** de FRAM), que un bloc de flash pagui el seu cable i no un errada, que una **escriptura pagui el sector** que littlefs ha d'esborrar, que vuit bytes de FRAM costin el bus I2C, i que amb els temps apagats el mateix bloc d'escriptura no demani res al rellotge |
| **Unitat** | `test/test_bar/` | La barra: que es quedi les 48 files de dalt, que es pinti quan canvia alguna cosa seva, que **no** es pinti quan no canvia res i que el gir se l'emporti amb la vista |
| **Contracte** | `test/test_luabind/` | Cada funció de `30 · API`: que existeixi, que torni el que diu, i **què fa quan la capacitat no hi és**. I el que **costa** l'intèrpret: amb una banda que diu el preu d'una instrucció, un bucle de dues mil sumes en paga el doble a quatre mil, i una banda que en diu zero —una placa— no en paga cap (docs/85) |
| **Shell** | `test/test_shell/` | Les ordres del prompt responen i no peten, `cat` i `hexdump` inclosos, **i el que costa es conta**: una crida pel VFS és una fila del seu comptador amb el seu temps, `stats` l'ensenya i `stats reset` la torna a zero, i una línia de log porta sempre la seva lletra de nivell i la seva etiqueta |
| **App** | `test/test_apps/` | Apps de Lua senceres: el manifest, l'intèrpret, les promeses, la consola i el codi de sortida junts, **i el comptador d'una crida que torna una promesa, que ha de portar el temps de l'espera i no el de la trucada**. La consola s'escriu a un fitxer (`dup2` sobre `STDOUT_FILENO`) i el que l'app ha escrit es comprova lletra a lletra. També **el camí d'una persona pels controls**: el dial canvia el focus, el centre activa el botó i el tàctil fa el mateix amb les coordenades de la vista, amb un `ui.control` genèric que també és enfocable. I **el rellotge de fitxatge amb la cara dels seus botons** (0.173.0): la cara és al disc del test, la línia que diu que les tecles diuen paraules **no** surt al registre, i el vidre té tinta dins de cada una de les tres tecles — comptada sobre `level_at`. I **les cares d'una pàgina** (0.177.1): l'app `fonts` obre **quatre** mostres seguides, torna a la lleixa entre una i l'altra, i la quarta no pot dir «there is no room for another face» perquè la cara de cada mostra es dona amb la seva pàgina |
| **Maquinari** | `test/device/` | Una llista de comprovacions que només es poden fer amb la placa a la mà (encara no hi és) |

Regles:

- **Una prova per canvi.** Curta, i que mesuri la **conseqüència**, no que la funció existeixi.
- **Les proves han de fallar, no petar.** Si una prova peta en comptes de fallar, la prova està
  mal escrita.
- **Trencada a propòsit.** Cada prova nova s'ha de veure vermella almenys una vegada, trencant el codi
  que vigila. Una prova que no s'ha vist fallar no se sap si mira res.
- La prova nova d'una crida de Lua ha d'incloure el **cas de la capacitat absent**: és el camí que
  més vegades es trencarà.
- **El que una prova desa, una prova ho torna.** Dues coses d'aquest emulador no són del procés i sí del terminal
  de qui el llança, i totes dues s'han vist quedar trencades (4/11):
  - **La consola.** `pump_captured`, `feed_captured` i `capture_begin` posen `stdout` en un fitxer amb `dup2`
    per llegir el que diu una app. Un `TEST_ASSERT` que falla surt per un `longjmp` de Unity i **no passa mai
    per la línia que el torna a posar**: la fallada i totes les proves de després s'escrivien al fitxer, i el
    `pio test` es quedava esperant un resum que no arribava (i el matava amb SIGHUP). La consola es torna a
    `tearDown`, que Unity crida passi el que passi, i **el que hi havia capturat es torna a dir** quan la prova
    ha fallat, que és l'única vegada que algú el vol llegir.
  - **El terminal.** `pal::init()` el posa en mode cru (sense eco i sense línia) i `pal::shutdown()` el torna,
    però una suite no en diu mai res: s'acabava amb el terminal de qui havia llançat les proves sense eco fins
    a un `reset`. El PAL de l'emulador instal·la `atexit` en encendre el mode cru, o sigui que el terminal es torna
    encara que el procés acabi en un `exit` d'una fallada. Comprovat amb un pty (`script -q -c 'stty -g; …;
    stty -g'`): sense el ganxo el `stty` de després és un altre, i amb el ganxo és el mateix.
- **El disc de la suite és un, i és el de tots els runs** (0.189.141): `test_apps` comparteix un disc de l'emulador entre
  casos **i entre execucions**, i el que una app desa a la memòria de claus (`cfg freq`, `cfg dst`, `cfg tz`) o al seu
  `/data` hi queda. Un cas que mor abans de tornar el que va escriure —`TEST_ASSERT_TRUE(cfg::freq_allowed(240))` quan el run
  d'abans havia deixat la 240 prohibida— **fa vermell el run següent, i el següent, i tots**: el vermell no és d'ordre sinó
  heretat, i es veu quan el cas passa sol i falla en sèrie. Cada cas posa el que necessita al principi (esborra
  `/data/life/settings.txt`, escriu la màscara de les velocitats i l'hora d'estiu) i el torna al final; `LUNOK_TEST=<cas>` i
  `LUNOK_FROM=<cas>` són per trobar-lo, no per declarar-lo passa.
- **Cap espera no és per sempre.** Un bucle de proves que espera una app acaba amb un pressupost de torns
  (`kTurnBudget`) i diu que no ha acabat; el que no pot passar és que la suite sencera s'aturi en un bucle
  que no acaba i que ningú sàpiga per què.
- **Cap prova no paga el temps del maquinari.** `Options::delays` neix **fals**, o sigui que una suite
  no espera els 1 ms d'una lectura del disc, ni els 86,8 µs d'un byte del port, ni el bus i la tinta
  d'una pintada, ni les tres transaccions del tàctil; la que mesura temps el posa a cert i ho diu
  (`test_ui`, `test_touch`). Al binari és al revés: els temps es paguen sempre, i `--no-delay` és el
  mateix commutador per a un guió (docs/85).
- **I una mesura de temps té marge per al planificador.** `test_disk` mesura el que costa escriure a la flash i a la
  NVS amb `delay_us`, que és un `sleep_for` de debò: cent vint-i-vuit dormides en un runner carregat s'allarguen el
  mil·lisegon que el sistema operatiu dedica a qui no hi és, i un sostre de 200 000 µs sobre un nominal de 134 600
  demanava mig mil·lisegon de mitjana per dormida (el CI del 13/11 va sortir vermell exactament així). El marge es
  posa pel costat de la fallada que el cas distingeix —un sector contra un per clau són 5,7 s— i no pel costat del
  número fi (0.179.58).
- **I la tinta que es paga és el rellotge de qui prem.** `test_apps` paga la tinta —la primera pàgina d'una app
  és un `gc16` de 450 ms del model— i el torn de l'app que llegeix la cua de gestos espera darrere d'aquest
  pintat: un cas que prem i mira quaranta mil·lisegons després llegeix una captura que es va tancar abans que
  l'app digués res, i passa quan corre tot sol —el pintat de l'execució anterior ja s'ha acabat— i falla a la
  suite. La recepta és la de `press_finger`: `pump_turns(1200)` abans de posar el dit i prou torns després
  perquè el moviment i el seu pintat hi càpiguen (0.179.53, el cas de 2048).
- **I una prova és amo del que llegeix, també de la desada d'una app.** El disc de `test_apps` és de la suite i
  les apps hi deixen el que hi deixen: `2048` desa la partida a `/data/2048/game.txt`, i el `run 2048 seed=7`
  que venia darrere d'un `run 2048 keys` **carregava** la partida de l'execució anterior, feta amb els daus de
  Lua, i la llavor no hi entrava: la meitat de les vegades les dues fitxes eren un quatre i una partida amb les
  fitxes a la paret esquerra s'empassava el swipe sense dir res. El cas esborra el fitxer, fa la partida amb la
  llavor i la torna a carregar per llegir-la (0.179.53).
- **I el `state` d'una app que un cas vol fer tornar, l'ha d'escriure després de buidar la memòria** (1.1.45): el bloc de
  la sessió viu **a la RAM** entre dos runs del mateix engegament, i `kernel::session::release_all()` el desa a la targeta
  *abans* de deixar-lo anar —és el camí de la pressió de memòria, que no pot perdre el que una app tenia (docs/75)—. Un cas
  que escriu `/session/<id>/state` i després crida `release_all()` veu com el seu fitxer és sobreescrit pel bloc vell i l'app
  arrenca com si no li haguessin dit res: primer es buida, després s'escriu. I perquè el bloc sobrevisqui a l'engegament, la
  placa ha de tornar **d'un son** (la marca `power`/`slept` al magatzem, docs/30), que és el que fa que `restore_session` no
  esborri aquesta clau.
- **La pantalla de l'usuari no es toca.** Si una prova o una comprovació necessita la finestra de
  l'emulador, s'obre en un X propi —un X virtual (`xvfb-run -a`, o `Xvfb :99`) o un servidor X que la
  prova encengui i apagui—, mai al `DISPLAY` de qui treballa. Així no es mou el ratolí, no es roba el
  focus ni es tapen finestres. `pio test` no enllaça SDL2 ni X11 i no obre cap finestra; la finestra
  és SDL2 quan hi és i X11 de reserva (docs/85).

## Que una app Lua funcioni a l'emulador vol dir…

…que el codi de l'app, el manifest, les promeses, la consola, el VFS i els pressupostos funcionen. **No**
vol dir que la placa vagi: a la placa hi ha un rellotge de debò, una flash de debò i un port sèrie de
debò.

## Què no es pot provar sense maquinari

| Cosa | Per què |
|---|---|
| Consum elèctric | L'emulador no té bateria |
| Temps real d'un `read` de flash o d'SD | L'emulador llegeix del disc, que és milers de vegades més ràpid |
| Desgast de la flash | No hi ha cicles que comptar |
| Despertar de son profund | No hi ha son |
| Latència del port sèrie i del monitor | Depèn del pont USB de la placa |
| Memòria de debò | 320 KB no es poden simular; es **limita** la VM amb `--mem-cap`, que és una aproximació |

La latència del port **sí** que es pot mesurar, només que des de fora de la placa: és
`tools/serial_ping.py`. Arrenca una app que respon `pong` a cada línia, hi envia deu línies i
cronometra cada anada i tornada des del PC. La placa ha d'estar al prompt i l'app que respon al disc:

```
tools/serial_ping.py --port /dev/ttyUSB0 --rounds 10
```

Dona mínim, mediana i màxim. El número inclou el port, la tasca lectora de consola, el torn del nucli,
la promesa i la tornada; no és el temps d'una operació de l'app. **El port pot ser `ttyUSB0` o
`ttyACM0`** segons el pont de la placa (docs/50), i `tools/serial_bridge.py` diu quin és sense obrir-lo.

**Si una pujada de firmware falla** amb `timeout` o `Failed to write to target RAM`, abans de tocar
res: mira quin pont és (`tools/serial_bridge.py`), i si és un WCH comprova que el port és el de debò.
El pla B que sempre funciona és baixar la velocitat a 115 200 a `boards/<id>.json`
(`upload.speed`).

Quan un número d'aquesta llista aparegui en un report, ha de portar la paraula «mesurat a la placa» i
amb què. Si no, va marcat com a pendent.

## La pila també es mesura abans de pujar res: `tools/check_stack.py` (0.118.0)

Una pila que es passa no la veu ni el compilador ni l'emulador: la veu la placa, i la veu com un reinici
(`***ERROR*** A stack overflow in task loopTask has been detected`). El compilador, en canvi, sí que pot
dir **quant gasta cada funció**, i ho fa amb `-fstack-usage`. `tools/check_stack.py` compila una llibreria
així i falla si una funció passa del pressupost:

```
python3 tools/check_stack.py                        # lib/img, 1 024 B per funció
python3 tools/check_stack.py --all --budget 4096    # el mapa de tot el firmware
```

- **Qui té pressupost estret és `lib/img`**, perquè els seus descodificadors corren a la tasca de l'app
  (`stack 7320 B free` al log d'arrencada) i una imatge d'un GIF s'enduia 16 656 B (docs/75).
- **Les llibreries que necessiten les capçaleres de la placa** (`pal_esp32`, `hal_paper`, …) no es poden
  compilar al PC: l'eina les **diu saltades** i no les mesura, en comptes de petar.
- **No és una prova i no executa codi del firmware**: compila objectes i llegeix els `.su` que deixa el
  compilador. Per això es pot córrer sense permís, com `pio run`.

## Proves que han d'existir abans de la primera fita

- La cua de temporitzadors ordena i programa **només la primera**.
- Un fitxer de 5 KB llegit amb una finestra de 512 B fa els accesses que toca i no carrega el fitxer.
- Un camí amb `..` dona `E_INVAL` i no arriba al backend.
- Un `await` fora d'una tasca dona `E_NOTASK`.
- Una alarma d'una app no carregada s'executa a la finestra d'alarma i el primer pla continua.
- Un error dins d'una finestra d'alarma no tomba el primer pla.

## Una prova que llegeix píxels encén el vidre (0.118.1)

**L'emulador neix amb tot apagat** —sense vidre, sense tàctil, sense targeta— perquè això és el que vol una mesura del treball de la placa, i `use_board("m5stack-paper")` canvia el model **sense encendre res**. Una prova que llegeix píxels ha de demanar-ho abans de fer el boot:

```cpp
emu::Options opts = emu::options();
opts.board = "m5stack-paper";
opts.display = true;
emu::set_options(opts);
kernel::boot(hal::platform());          // `hal::platform().display()` is null until this line
```

Sense això, `hal::platform().display()` és `nullptr` i `emu::memory_surface()` dona una pàgina que no s'ha pintat mai: la prova llegeix paper a tot arreu i la imatge que diu comprovar no hi és. Dues proves del torn 0.118.0 fallaven així i no pel codi que provaven (docs/85, docs/92 §33).

**I una app que la prova ha de veure a la pantalla s'ha de quedar viva** (`while true do sys.delay(20):await() end`), perquè quan una app s'acaba el sistema neteja el vidre (`ui::attach`, 0.37.0) i el que la prova vol llegir ja no hi és (docs/30).

**I el banc de proves del vidre és un projecte germà, no un entorn** (0.190.127, l'amo: *«Vull que facis possible això dels 60hz»*). El
`CMakeLists.txt` d'aquest projecte globa `src/` i no respecta cap `src_dir`, o sigui que qualsevol entorn nou del `platformio.ini` arrencaria
lunokOS sencer amb el `main` del banc a sobre. Per això viu a `tools/epd_video_probe`, amb el seu `platformio.ini`, el seu `CMakeLists.txt` i el
seu `sdkconfig.defaults` (copiat del de dalt: PSRAM octal, flaix QIO de 16 MB i la consola al USB-Serial-JTAG), i **no comparteix ni una línia amb
`src/` ni amb `lib/`**. Es compila i es grava des de la seva carpeta:

```
cd tools/epd_video_probe && pio run -t upload    # el banc
cd ../.. && pio run -e lilygo-t5s3-idf -t upload # i el sistema, per tornar-hi
```

Porta la mateixa taula de particions que el sistema, o sigui que el flaix no s'ha de repartir de nou i el disc i la NVS no es toquen; el que sí
que passa és que el banc **sobreescriu la partició de l'aplicació**, i per això el camí de tornada és un flaish del sistema i no un reinici
(docs/70, docs/85, docs/95).

**I el script d'enllaç també es genera, i és el que va fer petar la Paper** (0.190.201): `memory.ld` i `sections.ld` surten de
`memory.ld.in` **preprocessat amb el `sdkconfig.h`**, i el que hi ha a dins que canvia amb la configuració no és cosí germà del
que no: la línia de la DRAM és

```
dram0_0_seg (RW) : org = 0x3FFB0000 + CONFIG_BTDM_RESERVE_DRAM
```

o sigui que **encendre el Bluetooth mou on comença `.data`** (de `0x3ffb0000` a `0x3ffbdb60` en aquesta placa), perquè els primers
quaranta-sis kilobytes i mig de DRAM són del controlador. El que va passar: esborrar el `sdkconfig` i recompilar **sí** que va
refer el `sdkconfig.h`, però el `memory.ld` es va quedar amb el de la configuració anterior (`+ 0`), i el binari va quedar enllaçat
amb `.data` a `0x3ffb0000` —la mateixa adreça que la regió que el controlador es reserva—. El símptoma no és d'enllaç sinó
d'arrencada, i és del tot críptic:

**I va tornar a passar a l'ATOM Matrix** (0.190.214, l'amo: *«l'estic compilant al matrix per provar»* i la placa va dir el mateix assert):
el `sdkconfig.m5-atom-matrix-idf` era de les 00:59 i el `memory.ld` de les 00:53, o sigui que la configuració nova reservava `0xdb5c` per al
Bluetooth i el mapa encara deia `dram0_0_seg org = 0x3FFB0000 + 0`. **La regla no és només «quan canvia una opció de memòria»**: esborrar el
`sdkconfig` de l'arrel perquè hi entri una clau nova dels `sdkconfig.defaults` **també** és un canvi de configuració, i el mapa s'ha de refer amb
ell. O sigui: cada vegada que es toca un `sdkconfig.defaults` —o s'esborra el `sdkconfig.<entorn>`— esborrar també `.pio/build/<entorn>` abans
de compilar, o el que es grava arrenca en un assert que no diu res de la causa.

**I el remei barat, que no és esborrar tot el build** (0.190.214, comprovat a l'ATOM Matrix): el `memory.ld` és l'únic d'aquests fitxers generats
que **no** és una sortida del build sinó de la configuració, o sigui que un `sdkconfig` nou el deixa vell i el build no el toca. Esborrant
només ell, el build el torna a fer:

```sh
rm -f .pio/build/<entorn>/memory.ld
pio run -e <entorn>          # 53 s, no una compilació sencera
```

I es comprova en un segon sobre l'`elf`: `nm | grep _data_start` ha de donar una adreça **per sobre** de `0x3FFB0000 + CONFIG_BTDM_RESERVE_DRAM`
(al Matrix, amb `0xdb5c`, són `0x3ffbdb60`); si dóna `0x3ffb…0…` baix, el mapa és vell i el que s'ha gravat arrenca en l'assert.

```
W (860) esp_psram: Virtual address not enough for PSRAM, map as much as we can. 4MB is mapped

assert failed: s_prepare_reserved_regions memory_layout_utils.c:94 (reserved[i + 1].start > reserved[i].start)
```

`reserved[i + 1].start > reserved[i].start` vol dir **dues regions reservades que comencen a la mateixa adreça**: `rom_bt_em`
(0x3ffb0000, del controlador) i `dram_data` (`_data_start`, que amb el script vell era 0x3ffb0000 també). La manera de
comprovar-ho sense la placa és llegir la taula del `.reserved_memory_address` del `elf` (catorze parells de vuit bytes) i veure
que les adreces d'inici pugen totes; i el remei és **`rm -rf .pio/build/<entorn>`** quan es toca una opció que mou el mapa de
memòria (`CONFIG_BTDM_RESERVE_DRAM`, `CONFIG_ESP32_TRACEMEM_RESERVE_DRAM`, el `himem`, la mida de la PSRAM). És la tercera
vegada que una cosa generada es queda enrere i diu que sí (docs/80, §el generat mana).
