# 95 · Mesures a la placa (full de camp)

Aquest full és el que cal mesurar **al maquinari**, per què serveix cada número i on va quan ja es
té. Neix de `docs/90`, i quan un número es pren aquí es copia al document que li toca i s'esborra
d'aquesta llista.

Regles de la casa, que valen per a tots els números d'aquí:

- **Un número sense «mesurat a la placa» i sense amb què s'ha mesurat no existeix** (docs/80).
- Cada mesura porta **la data** i **la placa** (v1.0 o v1.1, docs/50).
- Si una mesura no surt com diu «hauria de sortir», **això també és resultat**: s'apunta i s'obre
  feina, no s'esborra la fila.
- Per mesurar durades des de dins d'una app, **sempre `sys.time_ms()`** i mai `time.now()`
  (docs/60): el segon salta quan arriba una sincronització.

---

### El que queda per mesurar de la càmera (1.1.0, docs/47)

Tot el que hi ha aquí està escrit i compilat, i **cap d'aquests números s'ha pres en una placa**:

- el que triga el **primer arrencada** a fer el certificat EC P-256 (a l'emulador no hi ha mTLS i no es pot saber);
- que la **petjada** que surt pel consola sigui la mateixa abans i després d'un reinici (ara es calcula sempre sobre el DER del
  certificat, que és el número d'`openssl x509 -fingerprint -sha256`, i això és el que s'ha de veure en dues arrencades seguides);
- el **handshake** d'una connexió HTTPS a l'ESP32, que és el que decideix si una pàgina de controls és àgil o no;
- els **fps** d'un `/stream/` a VGA (el codi en permet deu; el que dona la placa no és el que diu el codi);
- els **mA** amb la càmera encesa, adormida i fent una foto amb el flaix —la cel·la és de 270 mAh i és el número que diu quant
  dura una càmera en un racet—;
- el **temps d'obrir el sensor** després d'un `sleep` (ho diu `/status/` amb `asleep`, i és el que una altra placa ha de saber
  abans de demanar una foto).

## A · El rellotge i el son (el que més falta)

### A-1 · D'on ve l'hora i què pot despertar la placa (1 minut)

```
lua
console.print('now ' .. time.now() .. ' from ' .. time.caps().source
  .. ' (wake ' .. time.caps().wake .. ')')
console.print('wake ' .. power.caps().wake .. ' source ' .. time.caps().source)
exit
```

La primera línia ha de dir `from rtc` —el `wake` de `time.caps()` només diu si la placa pot despertar
d'algun rellotge—, i la segona és la que dona les paraules: ha de dir
**`wake timer, clock source rtc`**. Si diu `soc` o `none` en comptes de `rtc`, la BM8563 no s'ha
llegit i **no val la pena mesurar res més d'aquesta secció** fins que això es digui `rtc`.

**Fet el 31/10 al Paper**: `now 1793483079 from rtc (wake yes)` i `wake timer, clock source rtc`.

| Què apuntar | On va |
|---|---|
| `source` = `rtc` / `soc` / `none` i la línia `wake` | `docs/50` (rellotge del Paper), `docs/90` pas 4 |

### A-2 · **La mesura que falta des del primer dia**: el son profund de deu minuts amb bateria

Respon tres preguntes alhora: el corrent **cau** de debò quan la placa s'apaga, la **alarma del
xip la torna a encendre**, i **quant deriva** el quars del xip.

```
power idle on
lua
alarm.at({in_ms = 600000, raise = true, persist = true})
power.sleep({mode = 'deep', in_ms = 600000})
exit
```

I tot seguit **desendolla el cable USB** (si no el desendolles, la placa no cau i el que es mesura
és el temporitzador del xip, no el quars). Passat el temps de *Sleep after* sense ningú a la consola
—cinc minuts si no s'ha tocat el desplegable, i es pot abaixar a cop de `cfg idle 5`—, el nucli
s'apaga sol fins a l'alarma; al cap de deu minuts la placa s'ha d'encendre **tota sola**, arrencar i
ensenyar `ALARM wake up … late N ms`.

Després, amb el cable posat:

```
power last
log
```

| Què apuntar | On va |
|---|---|
| `power last` diu **`(clock)`** → el corrent va caure i va ser el quars. Si diu `(timer)`, la placa **no** es va apagar (el cable era posat) | `docs/50` §«Apagar-se de debò» |
| El número `+N ms` (o `−N ms`) de deu minuts, i el `late N ms` de l'alarma | `docs/60` §Precisió i la fila «Precisió de l'entrega» |
| Que la placa s'hagi tornat a encendre sola (sí / no) | `docs/90` deure 2 («mesurar la política d'oci a la placa») |

**Tres tandes**, no una: una de deu minuts, una d'una hora i una de vuit hores si es pot (una
nit). El que importa és si l'error **creix amb el temps** (deriva del quars) o és fix (cost
d'arrencar).

**El 31/10 es va provar amb el cable posat** i va sortir `woke on the timer`: això vol dir que la
placa **no** es va apagar, i que A-2 continua pendent. És el senyal bo, de tota manera: `(timer)` amb
cable i `(clock)` sense són les dues meitats de la mateixa prova.

### A-3 · La granularitat de minut del comptador (5 minuts)

El comptador del xip, quan l'espera passa de 255 s, compta **minuts sencers** i pot disparar fins a
un minut abans (docs/60). Cal saber-ho de debò per decidir si val la pena armar 255 s + la resta.

```
lua
alarm.at({in_ms = 330000, raise = true, persist = true})
power.sleep({mode = 'deep', in_ms = 330000})
exit
```

(330 s són 5,5 minuts: el pla és de 6 minuts de rellotge.) Un cop despert:

```
power last
```

| Què apuntar | On va |
|---|---|
| El número de `late` / del drift: si surt entre `−60 000` i `+0 ms`, la granularitat és d'un minut tal com diu el full del xip | `docs/60`, i decideix si s'arma en dues tandes |

### A-4 · El son que **no** arriba a la seva hora (2 minuts)

Ha de quedar dit, no mesurat com una deriva: un son que es talla no prova res del rellotge.

```
sleep deep 600000
```

i, abans que passin deu minuts, **prémer PWR** (o posar el cable):

| Què apuntar | On va |
|---|---|
| Que surt `the sleep was cut short by …` i que `power last` porta `cut short` | Ja és a `docs/60` (31/10); es torna a comprovar aquí |

### A-5 · La precisió de l'entrega amb el sistema despert (2 minuts)

```
lua
local t0 = time.now_ms()
alarm.after(2000)
--
print('late ' .. (time.now_ms() - t0 - 2000) .. ' ms')
exit
```

| Què apuntar | On va |
|---|---|
| El número de mil·lisegons (`late N ms`) | `docs/60` §Precisió |

**Fet el 31/10 al Paper: `late 0 ms`.**

### A-6 · El son de vint segons des d'una app (2 minuts)

```
lua
local t0 = time.now_ms()
power.sleep({mode = 'deep', in_ms = 20000}):await()
print('the wake was ' .. (time.now_ms() - t0 - 20000) .. ' ms off (positive is late)')
exit
```

Dorm vint segons i, en tornar, diu quant s'ha desviat el despert.

| Què apuntar | On va |
|---|---|
| El número, i si diu `hour from: rtc` | `docs/60` §Precisió, al costat de A-5 |

**Fet el 31/10, amb el cable posat** (o sigui **son del xip**, no del quars): `woke on the timer,
+1191 ms` i `+1236 ms` en dues tandes, amb el cost d'arrencada a dins. El nucli ja el resta
(`hal::wake_error_ms`), així que **s'ha de repetir amb el firmware nou** per tenir el número net. El
que sí que va sortir net: `a wait of 1000 ms took 1002 ms of the clock` (0,2 %, quatre vegades menys
que el 6 % que semblava el son).

### A-7 · **La memòria RTC sobreviu al son** (3 minuts)

**Primer s'hi escriu**, o el que es llegeix són 7 168 zeros i no s'ha provat res:

```
lua
f = fs.open('/rtc', 'w') f:write('hola') f:close()
exit
hexdump /rtc
```

Després `sleep deep 20000` (o l'alarma de A-2) i, en tornar, `hexdump /rtc` una altra vegada: els
mateixos bytes han de ser-hi.

| Què apuntar | On va |
|---|---|
| Sí / no sobreviu (i si el xip la neteja quan cau el corrent) | `docs/50`, `docs/70` (fila `/rtc`) |

### A-8 · `poweroff` de debò (2 minuts, sense cable)
Sense cable: `poweroff` → la placa s'ha d'apagar del tot (la pantalla no hi és, així que es nota
perquè **la consola desapareix**). Prémer PWR → arrenca i `power last` **no** ha de dir cap deriva
nova.

Amb cable: `poweroff` → el corrent no cau i el xip queda en son profund; des de la 0.189.24 el son
arma **`ext0` sobre el GPIO38**, així que prémer la tecla del dial l'ha de tornar a despertar. Si no
ho fa, apuntar-ho: és el que diu si l'armat arriba abans que el corrent caigui.

| Què apuntar | On va |
|---|---|
| Amb bateria: es queda apagada i el botó la torna (sí / no) | `docs/50` §«`poweroff`: apagar sense tornar» |
| Amb cable: la tecla el desperta (sí / no) | `docs/50` §«Apagar tot el que es pot apagar» |

### A-10 · **El consum del `deepsleep`**, que és l'única cosa que en decideix l'ús (10 minuts, amb un mesurador USB)

La 0.189.25 deixa la placa **encesa i adormida** amb una tecla per tornar, i el número que la fa
servir o no és **el que consumeix en repòs**. No està mesurat, i per això docs/50 diu «dies i no
mesos» i no un número.

1. Amb el cable i un mesurador d'USB: apuntar el consum al prompt, amb la ràdio encesa i apagada.
2. `deepsleep` i deixar el mesurador quiet un minut: **el número del repòs** (xip + PSRAM en
   self-refresh + els reguladors; la meitat d'aquest corrent és la PSRAM i no el xip).
3. Prémer la tecla del dial: la placa ha de tornar **sola** (si cal un reset, l'`ext0` no ha armat
   res i és un error i no un número).
4. Amb la bateria, i amb el mesurador en sèrie: els mateixos dos números, que haurien de quadrar
   amb els del punt 1 i 2 llevat del que consumeixi el carregador.
5. Apuntar-ho a `docs/50` §«Apagar tot el que es pot apagar», canviant «uns quants mil·liamps» pel
   número. **La decisió de si això és prou per a un e-reader** és de l'amo, amb el número a la mà.

**I són dos repòs i no un** (0.200.69). El `poweroff` **deixa anar el pany**: el corrent cau i només queda la BM8563 amb
la pila de botó — **aquest és el número que el full del v1.1 anuncia (10 µA a 3,7 V) i el v1.0 no n'anuncia cap** —. El
`deepsleep` de la política, en canvi, **aguanta el pany** perquè una tecla pugui tornar la placa, o sigui que és un altre
número i més gran (xip adormit + PSRAM en self-refresh + el SY7088 i els seus reguladors). El mesurador ha de dir els dos, i
el primer punt de la llista és el que es compara amb el full del fabricant.

| Què apuntar | On va |
|---|---|
| El repòs en mA **amb el pany aguantat** (`deepsleep`) i **amb el pany deixat anar** (`poweroff`) | `docs/50` |
| El repòs en mA (cable) | `docs/50` |
| El repòs en mA (bateria) i els dies que en surten amb 1 150 mAh | `docs/50`, `docs/90` |
| Si la tecla el desperta de debò | `docs/50` (i si no, un error a `docs/90`) |

### A-11 · El flaix a 80 MHz, i les dues bandes que hi manaven (fet, 5/12)

El flaix d'aquesta placa anava a **40 MHz** i ho deia: el capçal de la imatge (`firmware.bin` i `bootloader.bin`, byte 3,
meitat baixa a zero) i l'arrencada (`SPI Speed : 40MHz`). Mentrestant, `sdkconfig.defaults.m5-paper-idf` deia
`CONFIG_ESPTOOLPY_FLASHFREQ_80M=y` i **no feia res**, perquè qui escriu el capçal és `board_build.f_flash` de
`boards/m5stack-paper.json`. Dues veritats en dos fitxers.

0.200.69 posa els dos a 80 i ho prova a la placa:

```
I (13) boot.esp32: SPI Speed      : 80MHz
I (823) boot: Loaded app from partition at offset 0x10000
lunokOS 0.200.69  m5stack-paper
```

**Provat**: arrenca, carrega l'app i arriba al primer torn, amb la imatge (byte 3 = `0x4F`) i el bootloader dient el mateix.
**El que no està provat** és el marge: una placa amb un flaix que no arribi a vuitanta el que faria és no arrencar, i això
ho diria el primer arrencada (i es recupera gravant els dos fitxers a quaranta una altra vegada — la ROM entra en mode
descàrrega igualment). Si alguna unitat es tornés boja amb el disc, el primer que s'ha de provar és tornar a 40.

### A-9 · La FRAM contesta i aguanta el corrent tret (5 minuts)

La **FM24C02** és el xip que no necessita el corrent, i el que ha de dir la placa és que hi és i que
s'hi pot escriure.

```
hexdump /fram
lua
f = fs.open('/fram', 'w')
f:write('hola fram')
f:close()
exit
hexdump /fram
```

Després, **treure el cable i la bateria** (o esperar que el xip perdi l'alimentació) i tornar:

```
hexdump /fram
```

| Què apuntar | On va |
|---|---|
| Que `/fram` surti a `mounts` (vol dir que el xip ha contestat a 0x50) i que els bytes segueixin allà després de treure el corrent | `docs/50` (fila FM24C02), `docs/70` (fila `/fram`) |
| Si `mounts` **no** la posa, el xip no contesta i el codi no s'ha de tocar: primer el maquinari | `docs/90` |

---

## B · La bateria

### B-1 · Els mil·livolts contra el multímetre (10 minuts, dos punts)

Respon si el divisor ×2 de GPIO35 i l'ADC diuen la veritat (docs/50).

1. Amb la bateria **plena** (o carregada fa poc): punta al `BAT` i al `GND`, apuntar mV.
2. `lua` i `power.battery()` (diu `mv`, `pct` i `charging`; `charging` pot ser `nil`, que vol dir
   «aquesta placa no ho sap»).
3. Repetir **a mitges** (que baixi una estona).

| Què apuntar | On va |
|---|---|
| mV multímetre / mV que diu el sistema / % de la corba, als dos punts | `docs/50` (fila Bateria), `docs/90` pas 5 |
| **Què costa llegir-la**: la fila `power.battery` de `stats` (a l'emulador són **400 µs** de quatre conversions d'ADC i ~1 ms de caracterització la primera vegada) | `docs/50`, `docs/85` |
| Si cal corregir el factor (avui `{35, 2}` a `lib/hal_paper/`) | Una línia del HAL |

**Vist el 31/10, amb el cable posat (o sigui carregant)**: `4246 mV, 100 %`. Els 4 246 mV són per
sobre d'una cel·la plena —és el carregador— i per això **aquesta mesura només val amb el cable tret**
i amb el multímetre al costat.

### B-2 · El divisor de la TimerCamera-F, que és el del fabricant i no el d'aquí (1.0.20, 10 minuts)

**Aquesta placa no s'ha mesurat mai**: el que fa el HAL és el que diu la llibreria del fabricant —
`raw_to_voltage(raw) / 0.661`, o sigui `{38, 1000, 661}`— i el que cal és el mateix cas B-1 amb la
seva cel·la de 270 mAh: punta al `BAT` i al `GND`, `power.battery()`, i els dos números al costat.

| Què apuntar | On va |
|---|---|
| mV del multímetre contra els del sistema, amb la cel·la plena i a mitges | `docs/50` (la llista de la placa, `docs/50`, secció de la TimerCamera) |
| Si el 0,661 és el divisor de debò d'aquesta tirada | Una línia de `lib/hal_timercam/` |
| **El que encara no s'ha provat de res**: que el pany de GPIO33 aguanti la placa sense cable, i que la BM8563 la torni a engegar a l'hora armada (el camí de `Power_Class::timerSleep`) | `docs/50`, `docs/60`, i el pas A-2 amb aquesta placa |

---

## C · El disc

### C-1 · Què costa una lectura de flash o de targeta (5 minuts)

`docs/85` fa servir **1 ms** de flash i el doble a la targeta: és una aproximació fins que algú la
mesuri.

```
lua
t = sys.time_ms(); for i = 1, 50 do fs.read('/res/hola.txt') end; console.print((sys.time_ms() - t) / 50)
exit
```

(Les línies del prompt són de **128 B**: una línia més llarga s'ha de partir en dues, i per això el
`print` d'aquí no porta cap paraula.) El mateix amb un fitxer de la targeta (`/sd/…`, substituint el
camí), i una escriptura atòmica —una temporal al costat i un reanomenament— amb `fs.write`:

```
lua
t = sys.time_ms(); for i = 1, 20 do fs.write('/data/lua/t.txt', 'x') end; console.print((sys.time_ms() - t) / 20)
exit
```

| Què apuntar | On va |
|---|---|
| ms per lectura de flash, de targeta i per escriptura | `docs/85` (fila «Cost d'una lectura»), `docs/70`, `docs/90` |

### C-2 · La targeta a 20 MHz (5 minuts, experiment)

Avui va a **10 MHz** perquè els dos canvis es van fer junts i no se sap quin dels dos va salvar la
targeta (docs/90 pas 7).

1. Canviar `kSdPins` a `20000000` a `lib/hal_paper/src/hal_paper.cpp`, flashejar.
2. `mounts` i **deu** `ls /sd` seguits, i tornar a arrencar i repetir.

| Què apuntar | On va |
|---|---|
| Si a 20 MHz la targeta es munta sempre (deu de deu, dos arrencades) o falla | `docs/50` (SD), `docs/90` pas 7 |

---

## D · La consola i la ràdio

### D-1 · La latència del port sèrie (2 minuts)

Amb una app que respon `pong` al disc i la placa al prompt:

```
tools/serial_ping.py --port /dev/ttyUSB0 --rounds 10
```

(`tools/serial_bridge.py` diu quin port és, i pot ser `ttyUSB0` o `ttyACM0`.)

| Què apuntar | On va |
|---|---|
| Mínim, mediana i màxim de les deu anades i tornades, amb el nom del pont (CP2104 o CH9102) | `docs/80` §«La latència del port sí que es pot mesurar» |

### D-2 · El que costa esperar la consola (2 minuts)

El nucli diu al log, a cada arrencada, quant ha esperat la consola:

```
[D][SYS] console quiet after 12 ms
[D][SYS] console at the ceiling after 250 ms
```

La línia buida i el pont connectat han de donar **~12 ms**; amb el cable tret i la placa a bateria,
el pull-up del GPIO3 ha de fer el mateix. Si surt `at the ceiling`, el pin no és quiet: soroll, un
`break` o un pont que encara parla. El número que compta per a l'usuari és el `boot` de `stats`
(docs/95 E-3), que ha de baixar uns 230 ms respecte de la 0.190.20.

| Què apuntar | On va |
|---|---|
| Els dos números del log, amb cable i amb bateria, i el `boot` de `stats` abans i després | `docs/50` §La consola |

### D-2b · El que costa enviar una pàgina a 80 (3 minuts)

`[I][PANEL] paint 0,0 960x540 mode 5 gld16 … (214 ms on the wire as burst, 99 ms gathering, …)` i tot seguit
`[D][GLASS] flush gld16 799 ms`. La línia del `paint` ja separa el cable del `gather`; el que canvia amb la
**0.190.26** és el pas del processador: enviar al panell és una **espera** i va a 80 (`power::wait_cpu("a paint")`),
mentre que una imatge, una font o una pàgina d'epub són **feina** i van a 240 (`power::work_cpu`).

| Què apuntar | On va |
|---|---|
| El `gather` de la mateixa pàgina a 240 i a 80 (`power idle off` + `power cpu 240` / `power cpu 80`, i una pintada sencera) | docs/50 §La velocitat |
| El `flush` sencer de la mateixa pàgina en els dos passos | docs/50 §La velocitat |
| Els mil·liamps de la placa en repòs a 80 i a 240 (si hi ha pinça) | docs/50 §La velocitat |

La pregunta que respon: si el `gather` a 80 costa més temps del que estalvia en corrent. El compte que hi ha a
`docs/60` és que el panell triga 783 ms a tinta igualment, o sigui que el `gather` extra hauria de cabre dins d'aquests.

### D-2c · El son lleuger: què estalvia i què es perd (5 minuts)

El son lleuger (`sleep light 3000`, `power.sleep({mode='light'})`) **no el fa servir mai el nucli**: és una eina
manual, i el motiu és documentat (docs/60): amb l'APB parat, un caràcter que arriba pel port es perd. El que no hi ha
és el número.

```
sleep light 5000
```

| Què apuntar | On va |
|---|---|
| Els mil·liamps amb el son lleuger i sense, amb la pantalla quieta | docs/50 §El son |
| Si un caràcter escrit durant la son apareix després (una tecla a la consola mentre dorm) | docs/60 §Son |
| `awake after N ms` a la línia, contra els 5000 demanats | docs/50 §El son |
| El `power last` de la son, per saber quant ha derivat el temporitzador | docs/60 §La deriva |

Si els caràcters no es perden, el pas següent és que el **torn del nucli** (el `queue.pop` d'entre voltes) dormi
lleuger en lloc de fer `WFI`, que és on la placa passa la major part del temps quan no hi ha res a fer.

### D-3 · La ràdio i l'hora de debò (5 minuts)

```
wifi scan
ntp
http https://example.com
```

I, després de `ntp`, `lua` amb `console.print(time.caps().source)` per veure si l'hora ve del `rtc` o
del `soc`.

| Què apuntar | On va |
|---|---|
| Si `ntp` posa l'hora (i `time.caps().source` ja no diu `soc`), el codi HTTP i quants bytes | `docs/90` pas 6 (ja donat per bo; això és la comprovació) |

---

## E · Les tecles i la memòria

### E-1 · Quina tecla és quina (2 minuts)

La llibreria del fabricant es contradiu entre el capçalari i el README, i això decideix si la tecla
de dalt diu `up` o `down` (docs/90 pas 3).

```
button
lua
while true do
  local b = button.read()
  if b then console.print(b) end
  sys.delay(50)
end
exit
```

El bucle dona una funció a cada **posició** i diu on has premut, així que n'hi ha prou de prémer les tres
tecles **una per una** (no calen tres dits alhora: cada premuda surt a la consola) i llegir què diu.
`button` al prompt, sol, ja diu quina tecla és premuda en aquest moment.

| Què apuntar | On va |
|---|---|
| Per a cada tecla (esquerra, centre/PWR, dreta): què diu el bucle (`up`, `down` o el mig). Si la de dalt diu `down`, s'intercanvien dues línies de `kKeys` a `lib/hal_paper/` | `docs/50` (taula `kKeys`), `docs/90` pas 3 |

### E-2 · La memòria de debò (2 minuts)

```
mem
lua
local t0, peak = sys.time_ms(), 0
for i = 1, 100 do
  sys.delay(1)
  local used = sys.heap().used
  if used > peak then peak = used end
end
console.print('100 waits in ' .. (sys.time_ms() - t0) .. ' ms')
console.print('heap used ' .. sys.heap().used .. ' B, peak ' .. peak .. ' B')
exit
```

| Què apuntar | On va |
|---|---|
| `free heap`, `min free heap` i `largest block` al prompt; i el que diu el bucle (`heap used`, `peak`) | `docs/75` §1 i §2 |

**Fet el 31/10 al Paper**: `100 waits in 101 ms`, `heap used 37 883 B, peak 37 883 B`.
El `limit 65 536 B` que sortia llavors era el sostre per defecte, perquè **la mesura és d'abans de la
0.7.0**: des de la 0.7.0 el Paper contesta **4 194 304 B** (la PSRAM mapejada, docs/75) i aquesta
línia és la que s'ha de tornar a llegir.

### E-3 · Què costa arrencar (1 minut)
És el tros que li queda al número de A-6 quan el nucli ja ha restat el que mesura ell: carregador
d'arrencada, banner, flash, targeta i ajustos. Just després d'una arrencada o de tornar d'un son:

```
lua
console.print(sys.time_ms())
exit
```

El número és **ms des que el firmware comença a córrer**, i és el que s'ha de saber per llegir un
despert amb precisió de mil·lisegons (el de A-6 i el de A-2).

| Què apuntar | On va |
|---|---|
| ms fins al prompt | `docs/60` §Precisió |

### E-4 · La PSRAM hi és i una app la pot fer servir (5 minuts)

```
mem
lua
console.print('extra ' .. sys.heap().extra_total .. ' free ' .. sys.heap().extra_free)
local t = {}
for i = 1, 60000 do t[i] = i end
console.print('holding ' .. #t)
t = nil
collectgarbage()
console.print('free ' .. sys.heap().extra_free)
exit
```

Ha de dir `holding 60000` i, després, que la memòria ha tornat.

| Què apuntar | On va |
|---|---|
| Que `mem` digui `extra memory  4067 of 4095 KB usable, of 8192 KB on the chip (psram)` i que `sys.heap().extra_total` sigui **4194304** | `docs/75` §«La memòria extra», `docs/50` (fila PSRAM) |
| Si `extra_total` és 0, la PSRAM no ha arrencat: mirar `BOARD_HAS_PSRAM` abans de tocar res més | `docs/90` |

**Fet el 31/10 amb la 0.7.1**: `mem` → `free heap 162 728`, `min free heap 156 648` i
**`extra memory 4067 of 4095 KB free (psram)`** (abans deia `of 8192`, que era el xip i no el que es pot
mapejar). Des de la **0.8.1** la línia diu els **tres** números —`4067 of 4095 KB usable, of 8192 KB on
the chip`— perquè el primer que es va veure a la placa va ser una contradicció (docs/75). Queda la
segona meitat: la taula de 60 000 enters i veure `holding 60000`.

**Comprovat a l'emulador el 31/10 amb la 0.8.1** (179 de 179 proves i els tres builds en `SUCCESS`):
`test_the_extra_memory_is_there_for_any_app` mesura el xip a **8 388 608 B** i el que la CPU adreça a
**4 194 304 B**, i l'app d'un megabyte hi cap. El que falta és el mateix número **llegit a la placa**.

### E-5 · L'aire (2 minuts)

```
lua
while true do
  console.print(string.format('air %.1f C %.1f %%', env.read()))
  sys.delay(2000)
end
exit
```

Ha de dir `air 21.5 C 48.0 %` cada dos segons (els números són els que doni la sala).

| Què apuntar | On va |
|---|---|
| Que `caps` digui **`env yes`** al Paper i que `env.read()` doni una temperatura i una humitat que **quadrin amb un termòmetre** de la mateixa sala (±1 °C i ±5 %) | `docs/50` (fila SHT30), `docs/30` (§`env`) |
| Si `caps` diu `env no`, el xip no ha contestat: mirar el log (`i2c: …`) abans de culpar el driver | `docs/50` |

**Si el número no quadra** amb el termòmetre, no es canvia la fórmula: el full de dades del SHT30 és
el que és, i el que s'ha de mirar és si el xip s'escalfa amb la resta de la placa (l'autocalefacció és
un error conegut d'aquest muntatge i es veu deixant-lo quiet deu minuts).

**El que va dir la placa el primer cop (1/11, versió 0.10.0)**, i que és el motiu pel qual aquesta
prova encara no té número:

```
lunokOS 0.10.0  m5stack-paper
sd: /sd mounted, 15193 MB
i2c: read of 44 failed (ESP_ERR_TIMEOUT)

lunok> caps
  env  no
lunok> lua
lua> console.print(string.format('air %.1f C %.1f %%', env.read()))
this board has no ambient sensor
```

El xip **hi era i contestava l'adreça** (l'escriptura de la comanda no va fallar): el que no hi cabia
era l'espera. El driver d'aquest IDF deixa **100 µs** de clock stretching i el SHT30 n'aguanta fins a
**6 ms**, o sigui que el mestre el va comptar com un bus mort, va resetejar el bus i va deixar el
sensor sense anunciar. La 0.10.1 apuja el sostre a **13,1 ms**; el detall i les comptes són a
`docs/50` («El bus ha de deixar que el xip aguanti el rellotge»).

**I amb la 0.10.1, l'1/11, la placa diu**:

```
lunokOS 0.10.1  m5stack-paper
sd: /sd mounted, 15193 MB

lunok> caps
  env  yes          (14 de 18: la fila passa de «no» a «sí»)
lunok> lua
lua> console.print(string.format('air %.1f C %.1f %%', env.read()))
air 21.1 C 63.5 %
air 21.1 C 63.5 %
```

Dues lectures seguides iguals i sense cap línia `i2c:` al log: **el sensor contesta i la mesura arriba
sencera amb els dos CRCs bons**. El que queda d'aquesta prova és **una** cosa, i és la que cap
número de firmware pot dir: que aquests 21,1 °C i aquest 63,5 % **quadrin amb un termòmetre** de la
mateixa sala (±1 °C i ±5 %).

### E-6 · El tàctil (5 minuts)

El que es mesura aquí és **en quin marc compta aquest xip** —que és el que la crida de Lua necessita
saber— i **la velocitat de mostra**.

```
# a l'arrencada, abans del prompt, surt una línia:
touch: GT911 at 0x5d, config 66, 540x960, 2 fingers
```

**El que va dir la placa l'1/11 amb la 0.11.0**: aquesta línia i, abans, un `i2c: read of 14:8140 failed
(ESP_FAIL)` que **era soroll i ja no hi és** (0.13.0): preguntar a una adreça on no hi ha ningú no és una
avaria, i el bus té ara `present(address)` —una lectura d'un byte que no diu res— perquè el probe
pregunti qui hi ha abans de llegir-li el producte. O sigui que aquesta unitat **contesta a 0x5D** (no a
0x14), la seva configuració és la **66**, compta en un marc de **540 × 960** i està configurada per a **dos
dits** i no cinc: `touch.caps().points` dona 2, que és el que el xip reportarà de debò.

**El marc, tancat l'1/11 amb la 0.18.1**: quatre tocs, un a cada cantonada de la pàgina vertical de
fàbrica (270), llegint el primer marc de cada toc que deia la consola:

| Toc | `raw` del xip | Pàgina |
|---|---|---|
| dalt a l'esquerra (el rellotge) | `46,28` | `46,0` |
| dalt a la dreta | `515,49` | `515,21` |
| baix a l'esquerra | `31,926` | `31,898` |
| baix a la dreta | `500,920` | `500,892` |

La `x` creix cap a la dreta i la `y` cap avall, igual que es pinta la pàgina: **ni quart de volta ni
mirall**, i amb la pàgina de fàbrica el gir és **zero** (`kChipPage = 270`). El que va costar trobar-ho no
va ser el xip sinó un error meu de gir encadenat —un toc al rellotge sortia a `539,900`, a baix a la
dreta— que està explicat a `docs/50` i té prova al PC. La línia de consola que ho va dir **s'ha tret**
(0.18.2): una línia per toc no és una consola que es pugui fer servir. Per a una altra placa o un altre
panell, es torna a posar allà mateix.

**L'1/11 amb la 0.19.0, una app que llegia el panell** (un minut de dit a sobre del vidre): la línia de l'arrencada és la
de dalt, i el que va dir la consola és el que es volia veure:

```
glass 540 x 932, up to 2 fingers
long at 294,171 after 1002 ms
#0 432,323 s28  #1 104,787 s30        (sis torns seguits mentre els dos dits no es movien; al sisè, 427,330 i 110,784)
```

Tres coses queden mesurades aquí: **els dos punts alhora** (el xip en dona dos i la crida els torna tots dos,
cadascun amb la seva mida de contacte), **el gest de prémer llarg** amb la seva durada —1002 ms, o sigui que
el llindar de 1000 ms es compleix amb la dada de la placa i no amb la de l'emulador— i **que els punts no es
congelen**: mentre el dit no es mou les coordenades es repeteixen (és el que ha de fer), i es mouen de
seguida que el dit es mou.

**L'emulador ja simula el xip (1/11, 0.24.0)**: `--touch` dona a l'emulador un GT911 en el marc d'aquesta unitat
—540 × 960, dos dits, mides 28 i 30— que costa **400 µs per torn sense dit i 2 550 amb dos** (tres
transaccions a 100 kHz) i que **dona el marc una vegada per escombrat**, o sigui que un lector més ràpid
que el vidre llegeix «ningú» (docs/85). Les dues coses que falten aquí es poden comparar amb ell: la fila
`touch.read` de `stats` i els marcs que compta el dit. **I des de 0.174.4 el nucli pregunta el xip una
vegada per escombrat** —deu mil·lisegons, el que el vidre triga a tenir una cosa nova— i no a cada torn:
els 400 µs es paguen deu vegades per segon i no una per torn, que amb un torn d'un mil·lisegon era el 80 %
del processador (docs/50).

| Què apuntar | On va |
|---|---|
| **La velocitat de mostra**: arrossegar el dit de pressa d'una banda a l'altra i comptar quants frames dona el xip en un segon. El `M5GFX` dedueix els Hz de `0x8056` (`5 + (byte & 0x0F)`); aquest número és el que es compara amb el que conta el dit | `docs/50` |
| **El cost d'una lectura**: `stats` i apuntar la fila `touch.read`. A l'emulador són **400 µs** sense dit i **1 830 amb un dit** (l'estat, el marc i el zero, a 100 kHz, docs/50) i a la placa ha de ser el mateix o més, perquè el bus és compartit amb el rellotge, la FRAM i el SHT30. **La fila compta lectures del xip i no torns** (0.174.4): una lectura per escombrat, deu per segon, i el que es compara amb la placa és el nombre de lectures i el que dura cadascuna | `docs/50`, `docs/75` |
| Si la línia no surt o diu `no answer at 0x14 or 0x5D`, mirar abans el log de la I2C (`i2c: …`): el tàctil va al mateix bus que el rellotge i el sensor | `docs/50` |

### E-7 · El panell: el handshake i la primera pàgina (5 minuts)

El controlador contesta per SPI i el que es mesura aquí és **si la imatge arriba sencera i recta**, en
quin sentit van els nivells i quant triga un `gc16`. La línia de l'arrencada és el handshake sencer:

```
panel: 960x540, image at 0x001236e0, words 03c0 021c 36e0 0012 6d35 7374
```

**El que va dir la placa l'1/11 amb la 0.12.0**: exactament la línia de dalt, i el número que la fa
de fiar és `0x001236e0`, perquè és **l'adreça que el fabricant té escrita a mà al seu
driver** (`_tar_memaddr = 0x001236E0`) quan va deixar de refiar-se de `GetDeviceInfo`. Que el
controlador me'n torni la mateixa vol dir que el que he llegit i el que hi ha al vidre són la mateixa
placa. Els quatre mots següents (`03c0 021c` = 960 i 540, i `36e0 0012` = l'adreça) són els que es
comproven a ull.

**I la pàgina surt recta amb la 0.13.0** (dit a la placa l'1/11): el marc, l'escala de 16 nivells i els
cinc quadres arriben sencers després d'enviar **un sol preàmbul de dades per trama** en lloc d'un per
mot. El que encara no està mesurat és el temps del `gc16` i el sentit dels nivells: el número que dirà
una pàgina de prova quan es torni a córrer.

**I el segon de rampa només el paga un vidre fred** (0.190.22): `It8951::begin` pregunta la línia de BUSY
abans de `power_on()`; si és alta, arma el controlador sense ciclar el rail i el log diu
`[I][PANEL] the panel was already up: the second of ramp is not owed`. El `boot` de `stats` ha de baixar
~1 s en un reinici o un despert amb el rail conservat (el `[I][PANEL] busy reads 1`); si el segon es paga,
el vidre era fred (la bateria, el `poweroff`) o el `rest()` de la baixada l'havia adormit.

Abans d'això, el handshake va fallar de quatre maneres i cadascuna té el seu nom al log. Serveix per
no tornar-hi:

| Línia | Què vol dir |
|---|---|
| `SYS_RUN did not go out: busy stayed low (busy reads 0)` | el rail del panell (GPIO23) no ha pujat: el fabricant hi espera **1000 ms** i no n'hi ha prou amb 100 |
| `…: bus refused the prefix` | `ESP_ERR_INVALID_ARG` d'`spi_master.c`: un `CS_KEEP_ACTIVE` sense `spi_device_acquire_bus()` |
| `…: the pack-write register did not take` | el registre `0x0004` no ha acceptat l'escriptura |
| `GetDeviceInfo did not come back (…; words …)` | la lectura dels 20 mots no ha tornat; `ffff` és un MISO en alt, `0000` un en baix |

**I l'error que va costar la pàgina torçada**: `LISAR` no és `0x0200`. Les adreces de debò són a
`utility/IT8951_Defines.h` del fabricant, que les escriu com a sumes i no com a números:

| Registre | Suma del fabricant | Adreça | Què passava amb la meva |
|---|---|---|---|
| `LISAR` (mot baix) | `MCSR_BASE_ADDR (0x0200) + 0x0008` | **0x0208** | escrivia a `0x0200`, que és **`MCSR`**, un registre d'estat del convertidor |
| `LISAR` (mot alt) | `+ 0x000A` | **0x020A** | escrivia a `0x0202` |
| `LUTAFSR` | `DISPLAY_REG_BASE (0x1000) + 0x0224` | **0x1224** | preguntava a `0x0000`, així que `display.idle()` no s'acabava mai |

**L'1/11 amb la 0.19.0, la pàgina de prova** (un marc, una escala de 16 nivells i cinc quadres):

```
panel: 540x960 turned 270 (glass 960x540), image at 0x001236e0, words 03c0 021c 36e0 0012
ui: view 540x932 at 0,28, 251640 bytes of canvas

view 540 x 932 at 0,28, 16 levels
2 region(s) with damage
paint asked; waiting for the glass
done in about 120 ms
```

Les **dues regions** són les dues qualitats que la pàgina demana (la vora i els quadres d'un costat, l'escala
de setze nivells de l'altre), i és el que la pregunta 4 volia veure: un sol `present` que en porta dues.

**I una cosa que aquest número no diu, i que s'ha de dir clar: `~120 ms` no és el temps del pintat.** L'app
espera 120 ms **ella mateixa** (`sys.delay(120)`, perquè la primera lectura de `LUTAFSR` no serveix) i
després pregunta `ui.idle()`; el que el número vol dir és «als 120 ms ja no pintava», i el `+120` de la
suma és la mateixa espera. Amb el fabricant dient **450 ms** per a `GC16`, una espera de 120 ms **no pot
mesurar-lo**: el bucle surt a la primera pregunta. Per tenir el número de debò cal comptar des d'abans del
`present` i no donar la primera lectura per bona: fins a la 0.19.1 **aquest número no existia**.

**I des de la 0.19.2 es pot prendre, perquè les dues meitats del problema s'han tancat:**

- **El conductor ja no diu que ha acabat abans que el motor hagi començat.** Guarda **quan es va demanar
  el pintat** i no contesta que sí fins passats **20 ms** (`kEngineStartMs`, a `it8951.cpp`). És una
  **guarda i no una mesura** —ningú no ha cronometrat quant triga el motor a marcar-se ocupat, i el número
  només pot fer la resposta més tard, mai més aviat—, i serveix també per a l'espera del pintat anterior,
  que tenia el mateix forat: un `present` de dues qualitats podia enviar el segon a sobre d'un primer que
  encara no havia començat.
- **L'app compta des d'abans del `present`** i pregunta cada 10 ms, sense cap dormida pel mig. La línia
  que ara imprimeix és `the ink took %d ms` i **és el que es volia mesurar**.

**El primer número de debò, mesurat a la placa l'1/11 amb la 0.19.2:**

```
2 region(s) with damage, du and gc16
the ink took 1985 ms (asked with a poll of 10 ms)
```

**Què hi ha dins d'aquest 1985 ms**, perquè no és una sola cosa: el rellotge comença **abans** del
`present`, o sigui que inclou (a) l'enviament per SPI de les dues regions —la de `du` és la pàgina sencera,
**251 640 B**—, (b) el pintat de `du`, (c) l'espera del pintat anterior dins del segon `flush` i (d) el
pintat de `gc16` de l'escala. Són **dos pintats seguits** i no un.

**I el número no quadra amb el fabricant, i això és el resultat**: 450 ms per a un `gc16` de pàgina sencera
voldrien dir uns 0,6 s per a aquesta pàgina, i el que s'ha mesurat és **tres o quatre vegades més**. No se
sap encara si el que costa és **el motor, l'enviament o les dues coses**, i la mesura que ho separa és
un quadrat de prova: pinta **una sola qualitat per `present`** i des de la 0.19.3 imprimeix
`painted with du in N ms` i `erased with du in N ms` d'un quadrat de 40 × 40 —uns 800 B de transferència,
o sigui que el que surti allà és **el motor i prou**—. Amb els dos números al costat, el que queda és
l'enviament, i es pot atacar a part (l'amplada del bus i les trames per fila, `docs/50`).

**Què s'hi ha de veure, i què no.** El número **inclou els dos pintats de la pàgina** (la de `du` i
després la de `gc16`, que no poden anar alhora), o sigui que el que s'ha d'esperar és la **suma**: uns
120 + 450 = **570 ms** si els números del fabricant són els d'aquesta unitat. Per separar-los, la prova
és pintar **una sola qualitat** per `present` (una app de tres línies, o el quadrat de prova, que ja
pinta d'un mode cada vegada).

**L'emulador el descompon, i el que en surt és una pista i no una resposta (1/11, 0.23.0)**: el model de la
tinta (`docs/85`) fa aquesta pàgina amb **1 954 ms** —570 de tinta, 1 227 de cable i files per al `du` de
la vista (540 × 932) i 157 per al `gc16` de l'escala—, **1 970 ms** el camí sencer mesurat a l'emulador el
mateix dia, i per quadrar-la amb els 1 985 de la placa li cal suposar que **una fila costa un mil·lisegon
fora del cable**. Aquest mil·lisegon és el que no està mesurat, i les dues preguntes que el tanquen són
quant costa un `spi_device_transmit` d'una fila de 480 B i quantes files caben en una sola transacció. La
prova que ho separa és pintar **una línia fina al llarg de tot el vidre** (960 × 2, unes 960 files d'un
byte) i una **columna fina** (2 × 960, o sigui una fila de 270 bytes per cada costat): si la columna surt
molt més cara que la línia, el que es paga és la fila; si surten igual, el que es paga és el byte.

**I una segona cosa que aquest run ha destapat**: aquella pàgina es dibuixava amb **`du4`** —la vora,
el blanc i els quadres— i `du4` és, precisament, un dels modes que aquí dalt està mesurat com a **no pinta**.
La pàgina que es veu a la placa amb aquella versió pot ser la de la versió anterior. Des de la 0.19.1 la
pàgina fa servir `du` per a les regions ràpides i `gc16` per a l'escala.

**L'1/11 amb la 0.19.1, la mateixa pàgina amb `du`** (i mirant el vidre):

```
view 540 x 932 at 0,28, 16 levels
2 region(s) with damage
paint asked; waiting for the glass
done in about 120 ms
```

La sortida és la mateixa —**dues regions**, perquè les regions del mateix mode s'ajunten: la pàgina i la
vora amb `du` d'un costat, l'escala amb `gc16` de l'altre— i **la pàgina hi és sencera**: dit per qui mira
el vidre, «no veig cap problema al redibuixat». O sigui que qui no pintava era **el mode** i no el camí de
la composició ni la mida de la vista, i el que la 0.19.1 canvia és el mode. `du4` continua com a mesura
dient el que va dir el quadrat de prova (no va pintar), i **no s'ha tornat a provar** amb aquesta pàgina: si algun dia es
vol saber si pinta «a vegades», la prova és pintar dues meitats de la pàgina, una amb cada mode, i mirar
quina hi és.

Què apuntar:

| Què apuntar | On va |
|---|---|
| **Si la pàgina surt recta**: una pàgina de prova dibuixa un marc, una escala de 16 nivells i cinc quadres. El primer cop (1/11) va sortir **torçada**, i no era l'adreça de la imatge: era que s'enviava un `0x0000` davant de **cada** mot dins d'una trama amb el CS aguantat, o sigui el doble de bytes per fila. El fabricant ho pot fer perquè aixeca el CS a cada parell de mots i el controlador es resincronitza allà (vegeu `docs/50`, «El CS no es queda baix…») | `docs/50` |
| **El sentit dels nivells**: el fabricant deixa la pantalla blanca escrivint `0x0000FFFF` a la gram, o sigui que **15 és blanc i 0 és negre** en aquest controlador | `docs/50`, `docs/30` (§`display`) |
| **Quin mode es pot fer servir de debò.** Mesurat l'1/11 amb un quadrat de prova i la imatge de 4 bits: `gc16` pinta (la pàgina sencera va sortir blanca i recta) i **`du` pinta però no neteja** —un quadrat negre esborrat amb `du` deixa el rastre gris i, al cap d'una estona, la pàgina té zones més fosques i les vores de les vegades anteriors—. **`du4` i `a2` no van pintar res**: el `present` responia `true` i el vidre no canviava. Conseqüència pràctica: pintar amb `du` i **esborrar amb `gc16` sobre la mateixa regió** és el que deixa el blanc net costant només la regió. **El quadrat de prova esborra amb `du` a posta** (4/11): la pàgina és sobre el dany, i amb `gc16` a cada quadrat acabava **més neta del que havia començat** —el rastre que havia de deixar el tornava a treure ella mateixa—; ara un quadrat de cada vint esborra amb `gc16`, perquè les dues qualitats es vegin al costat. **L'emulador és més optimista que aquesta unitat**: simula el parpelleig d'`a2` i el rastre de `du4` del full del fabricant, i aquí el que cal és tornar a mirar si el vidre els fa (docs/85) | `docs/50` |
| **Quant fantasma deixa un `du`, en nivells**: pintar un esglaó de setze nivells amb `gc16`, repintar-lo de blanc amb `du` i mirar quina diferència queda entre les bandes. És el número que fixa `keep_of_16` a `emu_ink.cpp`: avui **cinc setzens** al `du` i **set** al `du4`, **un** al `gld16`, amb un sostre de brutícia de **quatre** que compta `dirt >> 2` setzens en la barreja (docs/85). I el gra: cinc píxels de cada mil fallen un nivell o dos al `du` | `docs/50`, `docs/85` |
| **El temps d'un `gc16`**: una pàgina que compti els mil·lisegons del seu `present` diu `the ink took N ms`, comptat **des d'abans del `present`** fins que `ui.idle()` diu que sí. El fabricant documenta **450 ms** per a `GC16` i **290 ms** per a `A2`, i la pàgina porta **dos pintats** (du i gc16), o sigui que el número és la suma. La primera lectura de `LUTAFSR` no servia —el motor no es marca ocupat en el mateix instant, i la mesura va dir `0 ms` l'1/11 amb la pàgina encara movent tinta— i des de la 0.19.2 el conductor no deixa respondre abans de 20 ms | `docs/50`, `docs/75` |
| **El `init`**: el primer `kInit` és el de dos segons i el que neteja la fantasma; no s'ha de fer servir per a res més | `docs/30` |

### E-8 · La capa de controls a la placa (5 minuts)

El que es mesura aquí és **que la composició i el dany no depenguin del vidre**: les mateixes línies a la
placa que a l'emulador. La línia de l'arrencada
diu la mida de la vista i quants bytes té el canvas de l'app:

```
ui: view 540x932 at 0,28, 251640 bytes of canvas
```

Són **540 × 932** (960 menys els 28 de la barra d'aleshores) i **251 640 B**, que són els mateixos bytes
que `docs/75` comptava per a una pàgina de quatre bits: `540 × 932 / 2`. **Des de la 0.52.0** la barra fa
48 files, la vista és **540 × 912** i el canvas **246 240 B**; la mesura de sota és la de l'1/11.

**L'1/11 amb la 0.19.0, dos canvas i un botó a la placa**:

```
layers: view 540 x 932 at 0,28
layers: 1 draw of the panel, and the page is on the glass
layers: 1 draw of the panel after a present with nothing new
layers: 2 draw of the panel after the button moved
layers: button is canvas 120x40 at 30,20, its father is slot 3
layers: the box that holds it is canvas 160x60 at 20,60 and has no view of its own
layers: after the dot went away, canvas (gone)
```

**I són exactament les mateixes sis línies que dona l'emulador** (`program --board m5stack-paper --display
--script …`), número per número: els comptes `1 / 1 / 2`, el pare al **slot 3**, el marc sense vista i
`canvas (gone)`. O sigui que la capa de controls no depèn del vidre: el que es prova al PC és el que passa a
la placa.

**I el quadrat de prova amb la 0.19.0**:

```
square at 443,110 44x44 (du), 1 region(s) with damage
painted, 0 region(s) left, idle says true
```

Una regió per quadrat, i cap deixa enrere. El `idle says true` és immediatament després del `present` i diu
el que ha de dir: `du` d'un quadrat de 44 × 44 no és una pàgina.

### E-9 · El que costa, amb `stats` (2 minuts)

La primera mesura de qualsevol cosa lenta és aquesta, i no cal cronòmetre: `stats` dona **quantes
vegades, quant de temps, la mitjana, el mínim, el màxim i quan va ser l'última** de cada porta del
sistema, i tres línies que ho tanquen —els torns del nucli, el torn de l'app i la suma de les portes
contra la vida del sistema— (docs/30).

```
lunok> stats reset     # la mesura d'una tirada i no d'una vida
lunok> run <app>
lunok> stats
```

**Què buscar-hi**:

| Símptoma | Què vol dir |
|---|---|
| Una porta amb moltes crides i un total alt | el camí passa per allà massa vegades: es mira qui la crida |
| Una porta amb poques crides i un **màxim** alt | hi ha una crida lenta de tant en tant: el mínim diu si és sempre o només de vegades |
| `doors` a prop del 100 % de la vida | el sistema no fa res més que esperar dispositius: el coll és al maquinari |
| `lua.run` alt i `lua.own` baix | l'app passa el temps demanant coses, no calculant |
| `turns` alt amb `kernel` baix | el nucli dona moltes voltes curtes: el que espera és un esdeveniment |
| `lua.own` d'un bucle conegut | **el preu d'una instrucció d'aquest intèrpret**: un bucle de deu mil sumes i la fila `lua.own` dona els ns per instrucció que s'han de posar a `--lua-cpu` (avui el model en diu **60 ns a 160 MHz**, docs/85). Des de la 0.169.3 no cal escriure el bucle: **`run luaperf`** el mesura i diu el número |
| `radio.up` amb un **total** alt i poques crides | la pila s'encén i s'apaga massa: cada encendre és el heap del ràdio i el que la placa no té si no hi ha PSRAM (docs/50) |
| `radio.tap` a prop de **12 ms** de mitjana | no és lentitud: és l'espera entre prémer i deixar anar, i el terra d'escriure una tecla per l'aire |
| `radio.scan` i `radio.pair` amb un **màxim** de segons | un aparell que no contesta o una lligadura que es refusa: es mira el registre, que diu quin dels dos |

**I el número que decideix si el pressupost d'un torn és massa gran és el de `run luaperf`** (0.169.3): el bucle de
tres instruccions que compta el bytecode —el mínim de tres tirades, amb el vidre quiet— i, després, mitja segona de
voltes per saber què val una tanda d'instruccions. Surt per consola i a la pàgina. El que va dir el 0.169.3, amb el
pressupost d'aleshores (100 000) i el seu veredicte —que després es va haver de corregir, més avall—:

```
luaperf: two lengths, 500000 and 2525252 laps: 198 and 198 ns a lap
luaperf: 2525252 laps in 500 ms: 75.8 turns, 66.0 ns an instruction
luaperf: a turn of 100000 instructions is worth 6.6 ms, the kernel's own turn in it
luaperf: a key waits at most 6.6 ms, against the 120 ms a page of ink costs
luaperf: the budget is nothing next to the glass: do not touch it
```

Aquell **6,6 ms és l'emulador** (el seu model de 60 ns per instrucció i el torn de 850 µs) i és d'una tanda de
100 000 instruccions, que era el pressupost d'aleshores. La darrera línia d'aquella captura **ja no s'hi diu**: el
veredicte són ara dues línies —`a key waits at most N ms, against the 120 ms a page of ink costs` i, segons el número,
`over 10 ms a hand waits: cut the slice with cfg turn` o `under 10 ms a hand does not notice it: the slice is not what
makes a key slow`— perquè la comparació bona és amb la mà i no amb el vidre (`apps/luaperf/luaperf.lua`, 0.174.7). A la
placa serà el que sigui que digui la placa, i per això l'app existeix. **I des de la 0.174.7 l'app no porta el número a
dins**: el pressupost és un ajust (`cfg turn`, 20 000 de sèrie) i `luaperf` el llegeix de `sys.turn()`, o sigui que la
línia `a turn of N instructions` diu la tanda que la placa té en vigor.

**I la decisió no és la que aquesta pàgina deia**: el 0.169.3 comparava la tanda amb els 120 ms d'una pàgina de tinta i
concloïa que un pressupost de 6,6 ms no tocava res. És la comparació equivocada, i l'amo la va corregir —*«vull un
sistema que respongui ràpid als botons i el touch»*—: el que ha de ser curt no és el torn contra la tinta, sinó el torn
contra **la mà**, perquè és el temps que el nucli triga a tornar a mirar el vidre i les tecles. Per això el de sèrie és
20 000 (1,2 ms al model) i per això el veredicte de l'app compara ara el que una tecla espera amb deu mil·lisegons i no
amb la pàgina.

**Què diu l'emulador i què no**: des de la 0.26.0 l'emulador **paga els temps de cada dispositiu** —blocs de
flash i sectors de targeta, el bus i la tinta del panell, les tres transaccions del tàctil, les quatre
conversions del gauge— i des de la 0.29.0 **també el codi de l'app** a la freqüència simulada, o sigui
que les files `flash.read`, `glass.flush`, `touch.read`, `power.battery` i `lua.own` es poden comparar
directament amb les de la placa. El que l'emulador **no** pot dir és el que no modela: el consum, la
freqüència real del xip i si el maquinari fa el que diu el full (docs/85).

---

### E-10 · El panell que deixa de contestar (el CS i la re-armada, 0.118.9)

**El símptoma, amb 0.118.8 a la placa el 7/11**: el logo de l'arrencada surt bé i **cap pàgina més**
no apareix mai —ni la d'una app, ni `splash boot-alt`, ni `splash hide` amb `0,0 960x540`—, i l'app
diu que ha presentat la pàgina. El log el delata en una sola línia, perquè el flag del motor es llegeix
tres cops per pintat:

```
[I][PANEL] engine flag 0000 -> 0000 -> 0000   (la splash)
[I][PANEL] paint 0,0 960x540 mode 7
[I][PANEL] engine flag ffff -> ffff -> ffff   (tot el que ve després)
```

`ffff` no és «ocupat»: és un **MISO que ningú condueix**. El controlador no està escoltant, per això
accepta el `DPY_AREA` i no pinta res, i per això el vidre es queda amb l'última imatge: la tinta
electrònica és biestable i no necessita alimentació per conservar-la. Un `0000` seria el mateix amb la
línia tirada avall. Cap rectangle no ho arregla, i per això les versions 0.118.6, 0.118.7 i 0.118.8
—que provaven àrees diferents— no van canviar res.

**La causa, i és al codi d'aquest repositori**: `PaperPlatform::caps()` crida `deselect_panel()` abans
de muntar la targeta —posa GPIO15 (el CS del panell) com a sortida normal i l'aguanta alt, perquè és un
pin d'estrap i el panell arrenca **seleccionat**, i això feia fallar la targeta (mesurat el 31/10)—.
Aquella crida es va escriure quan aquesta placa encara no tenia driver de pantalla. Des de la 0.115.0
l'arrencada pinta la splash **abans** que ningú demani les capacitats, o sigui que quan
`count_caps()` corre el panell **ja és un dispositiu del bus amb CS 15**, i `deselect_panel()` li
**pren el pin al perifèric**. Des d'aquell instant el controlador no torna a estar seleccionat: totes
les lectures tornen `ffff` i tots els `DPY_AREA` es queden en no res. L'ordre era tot el problema.

**El que canvia la 0.118.9**:

1. El parc del pin només es fa **mentre el panell no és un dispositiu del bus** (`panel_joined_`, que
   posa `display()`). La targeta continua tenint un bus sense un segon oient, i el panell conserva el
   seu CS tota la sessió.
2. I una xarxa a sota: `It8951::flush()` ja llegeix el flag abans de cada pintat, i un `ffff` ara
   **re-arma el controlador** (`revive()`: el rail avall i amunt, el handshake sencer i la imatge
   sencera enviada a una memòria que ha arrencat buida), fins a tres intents; si no torna, ho diu i no
   pinta més en comptes de pintar al buit. El log ho canta amb
   `[W][PANEL] the panel had stopped answering; the rail was cycled and it is back: …`.

**Què apuntar en tornar a la placa**:

| Què apuntar | On va |
|---|---|
| La línia `engine flag` del **primer pintat d'una app** ha de dir un número i no `ffff` (el `0000` de la splash és sa: el flag del motor és baix quan no hi ha res en marxa) | docs/50 |
| **Cap** `[W][PANEL] … the rail was cycled` durant una sessió normal: si en surt cap, alguna cosa torna a deixar el controlador sense CS o sense alimentació, i el que cal mirar és qui escriu GPIO15 o GPIO23 després de `display::boot` | docs/50 |
| El temps d'un pintat de pàgina sencera després de la re-armada (**el rail espera 1000 ms**, el número del fabricant): si la re-armada surt sovint, el que cal arreglar és la causa i no el número | docs/50, docs/75 |

### E-11 · Els tres estils d'enviament, amb el log (5 minuts)

**Què es mesura**: el mateix rectangle pintat amb els tres estils, i **el número que compta és el de la línia `GLASS` del
log** (0.189.67), que és el temps que ha costat la crida de `present` —la transferència i la comanda— i no la tinta:

```
[D][GLASS] flush du 194 ms (rows)
```

**Com es fa**:

```
panel flush rows     (i el mateix amb burst i amb 2bit)
```

i una app que pinti el mateix unes quantes vegades: la de `loading` serveix (frame de 64 × 64, `du`, unes quatre pintades
per segon a `rows`), i una pàgina sencera es mesura amb qualsevol app que canviï de pantalla, mirant la línia del `gc16`.

**La placa, el 15/11 (0.189.68), amb `splash hide` i `splash boot` i la franja de 48 × 540** —i el número que compta és
`on the wire`, la transferència sola, ara que la línia el separa de la tinta d'abans—:

| pintada | `rows` | `burst` | `2bit` |
|---|---|---|---|
| **pàgina** 960 × 540 (259 200 B; 129 600 amb `2bit`) | 665 ms | 662 ms | 552 ms |
| **franja** 48 × 540 (12 960 B; 6 480 amb `2bit`) | 81 ms | 24 ms | 19 ms |
| tinta de la pàgina anterior, que la crida paga igual | 1 180 ms | 1 180 ms | 1 181 ms |

**I això tomba el model que el projecte tenia escrit**: `burst` **no guanya res en una pàgina** (662 contra 665 ms) i `2bit`
n'estalvia un disset per cent i no la meitat. Si el que dominés fos el cable, `burst` hauria de fer els 259 200 B en uns
207 ms i `2bit` la meitat d'això. No passa. En canvi, en un rectangle petit el `burst` sí que es veu sencer —**81 ms a 24**,
tres vegades i mitja—, o sigui que el que es menja la pàgina **no és ni el nombre de transaccions ni el gruix del cable**.

I la segona tanda (0.189.69), amb el cable i la feina d'ajuntar les files comptats per separat, diu quina de les dues és:

| pintada | estil | cable | ajuntar | total |
|---|---|---|---|---|
| pàgina 960 × 540 | `rows` | 282 ms | 383 ms | 665 ms |
| pàgina 960 × 540 | `burst` | 229 ms | 433 ms | 662 ms |
| pàgina 960 × 540 | `2bit` | 111 ms | 441 ms | 552 ms |
| franja 48 × 540 | `rows` | 66 ms | 15 ms | 81 ms |
| franja 48 × 540 | `burst` | 10 ms | 14 ms | 24 ms |
| franja 48 × 540 | `2bit` | 5 ms | 14 ms | 19 ms |

**El cable és el que el model deia** —229 ms per a 259 200 B són 1,1 MB/s, un deu megahertz ben aprofitat— i `2bit` en fa
exactament la meitat (111 ms). I **el que costa una pàgina és girar-la**: 433 ms per a 518 400 píxels són **133 cicles per
píxel**, que és una fallada de memòria cau de la PSRAM per píxel i prou. A noranta graus una fila del vidre és una columna
de la imatge i el bucle la camina amb un salt de 270 bytes: 518 400 fallades × ~100 cicles a 160 MHz = **324 ms**, que és el
número mesurat.

**El que cal atacar, doncs, no és el bus sinó la rotació**, i hi ha dos camins:

1. **Que giri el controlador**: el camp de rotació de `LD_IMG_AREA` (el `0` que aquest driver hi posa sempre) i la imatge
   surt en ordre de pàgina, contigua a la PSRAM, sense girar-la gens. És el que fa el fabricant (`SetArea` amb `_rotate` i
   `UpdateArea` que tradueix el rectangle). **Risc**: el codi que toca (90 o 270) i el mapa del rectangle s'han de trobar a
   la placa, i és el tros de codi que més ensurt ha costat en aquest projecte.
2. **Fer el gir a bocins** (tiles): the transpose stays in software but reads the image in cache lines —32 píxels per
   fallada en comptes d'un—, o sigui unes vuit vegades menys fallades i uns 80–100 ms en comptes de 433. **Cap canvi de
   protocol.**

**I el preu d'una fila del camí de sempre queda mesurat dues vegades i coincideix**: ~100 µs de transacció per fila
(282 − 229 a la pàgina, 66 − 10 a la franja).

**La tercera tanda (0.189.70, placa el 15/11)**: el gir s'ajunta en bandes de vuit files i el tros del bus passa a 3 840
bytes. La pàgina, amb el vidre correcte i sense cap fila desplaçada:

| pintada | cable | ajuntar | total |
|---|---|---|---|
| pàgina, `burst` | 216 ms | **321 ms** | 537 ms (era 662) |
| pàgina, `rows` | 264 ms | **527 ms** | 791 ms (era 665) |

**La banda va guanyar cent quaranta mil·lisegons i en va fer perdre cent vint al camí de sempre**, i el segon és un regrés
del driver i no de la idea: el bucle nou, amb una sola fila de banda, és més lent que el vell. D'aquí surten dos arreglos
(0.189.71): el byte de la fila es fa al registre en comptes de portar tres taules per fila de la banda, i el camí de sempre
també ajunta per bandes (l'enviament segueix essent una fila per transacció, que és el que aquest estil és).

**La quarta tanda (0.189.72, placa el 15/11)**: els dos arreglos d'abans van deixar el número **clavat on era**: 321 ms
d'ajuntar amb `burst` i 319 amb `rows` —el regrés del camí de sempre sí que es va curar, de 527 a 319—. O sigui que ni les
tres taules per fila ni la memòria cau eren el coll: **el que costava era una crida de funció per píxel**.

La prova és al codi que genera el compilador, no en una sospita: amb `-Os` —que és el que l'Arduino posa per defecte i per
tant el que aquest projecte compila— una funció `inline` d'aquest tamany **no s'inlina**, i `objdump` deia `callx8` dins del
bucle. Amb `__attribute__((always_inline))` la crida desapareix. I el compte de píxels d'un byte, que era una variable, ara
són **dues funcions compilades d'una sola escriptura** (una lambda cridada amb una constant), perquè el compilador pugui
desenrotllar els dos o quatre píxels d'un byte.

**Pendent de mesurar**: `gathering` de la pàgina amb `burst` i amb `rows`, i la franja de 48 × 540 (que ha de dir ~10 ms de
cable i ~10 d'ajuntar). La pàgina ha de sortir igual: si surt girada, tombada o amb una fila desplaçada, el que falla és la
banda i es torna a `rows` per confirmar-ho.

**I la cinquena tanda (0.189.74) és l'experiment que discrimina** (placa el 15/11): `gathering` va seguir a **318 ms** amb el
`always_inline` i amb el byte al registre, o sigui que ni la crida per píxel ni el desenrotllament no hi eren el coll —o ja
no hi eren—. Queden dues explicacions i només una variable les separa: **el codi** o **la memòria** del xip. A 160 MHz (el
pas de repòs) una pàgina de 518 400 píxels costa 318 ms, que són **noranta-vuit cicles per píxel**: massa per a un grapat
d'instruccions i massa poc per a una fallada de memòria cau per píxel, i per això el que es fa ara és **pintar amb el
processador a 240** (`display::hold_for_a_paint()`, una finestra de 1 500 ms que el sistema mateix tanca).

- si `gathering` baixa a l'entorn de **210 ms**, el coll és el **codi** i el que cal és seguir-lo aprimant;
- si es queda a **318**, el coll és la **PSRAM**.

**I la resposta va ser el codi** (placa el 15/11): 318 → **232 ms** amb la mateixa pàgina i el doble de rellotge, o sigui
que la meitat del que queda són instruccions. El número ho diu tot: a 160 MHz, 318 ms per a 518 400 píxels són **noranta-vuit
cicles per píxel** — impossible per a un grapat d'instruccions, i la vista al codi compilat ho va confirmar: el bucle real
feia **trenta-cinc instruccions i tretze càrregues per píxel**, i vuit d'aquelles eren `l32i a2, N`, o sigui **cada variable
capturada per una lambda, tornada a llegir d'un punter a cada píxel**.

L'arreglo (0.189.75): res de lambda, els dos formats com dues especialitzacions de compilació (`column_walk_inside<2,4>` i
`<4,2>`), la imatge caminada amb punters que s'avancen i el byte de cada fila escrit una vegada. El bucle nou fa **onze
instruccions per píxel** —tres vegades menys— i només quan tota la banda cau dins la imatge, que és cada pintada normal; si
no, hi ha el camí general que comprova els límits.

**I la sisena tanda (0.189.75, placa el 15/11) tanca el cercle**: el mateix bucle fa **99 ms** —no els 100 que s'esperaven,
i no els 433 de què es partia— i el vidre surt bé amb els dos estils.

| pintada (CPU a 240) | cable | ajuntar | preparació |
|---|---|---|---|
| **pàgina** 960 × 540, `burst` | 214 ms | **99 ms** | **313 ms** |
| **pàgina** 960 × 540, `rows` | 259 ms | 100 ms | 359 ms |
| franja 48 × 540, `burst` | 10 ms | 3 ms | 13 ms |
| franja 48 × 540, `rows` | 60 ms | 3 ms | 63 ms |
| 36 × 88, `burst` | 1 ms | 1 ms | 2 ms |

**El camí d'aquest número, i és el resum de tota la feina**: 433 ms amb una fila per banda i el processador a 160 · 321 amb
vuit files · 232 amb el rellotge a 240 · **99 amb el bucle sense la lambda**. El que va ensenyar cada pas està als fulls de
dalt i cap d'ells es va poder endevinar: el primer es va veure mirant el rellotge, el segon comptant instruccions al binari.

**I l'estil per defecte era el dolent** (0.189.83): the boot painted with `rows` —259 ms of wire for a page and **59 for a strip
of 48 × 540**, against the 214 and **10** the bursts pay for the same bytes— and nothing in the system needed the old path, so
the bursts are the default now, with the rows kept for a board without the PSRAM of the stretch and `panel flush rows` to go
back in a breath. La preparació d'una pàgina queda en **312 ms** i la d'una franja en **13**.

**I el rellotge va caldre partir-lo en dos** (placa el 15/11, el que va deixar la pantalla clavada): amb tot el bus a
vint-i-quatre l'arrencada va dir

```
[I][PANEL] 270x480 turned 270 (glass 480x270), image at 0x010e010e, words 01e0 010e 010e 010e
```

que és **una lectura trencada**, no un panell: el `GetDeviceInfo` torna brossa a vint-i-quatre i el driver es creu un vidre de
270 × 480 amb la imatge en una adreça que no existeix. Les **escriptures** de píxels sí que aguanten vint-i-quatre (per això
la corba de sota es va poder mesurar amb el panell ja arrencat), i el que no aguanta és el **MISO**. Des de la 0.189.81 el bus
porta **dos dispositius**: un a deu megahertz per a les paraules —comandes, registres i tot el que llegeix— i un altre al
rellotge que demani `panel bus` per a la imatge. I el handshake té un guard nou: **quatre paraules que tornen el mateix número
no són un panell** i es refusen amb el motiu, en comptes de creure-se-les.

**I la tanda del rellotge, en una sola flaixada** (0.189.77, placa el 15/11): `panel bus` mou l'SPI en calent i la corba va
sortir neta i lineal, amb la pàgina sencera ben pintada a tots quatre passos:

| bus | `on the wire` d'una pàgina | franja 48 × 540 |
|---|---|---|
| 10 MHz | 214 ms | 10 ms |
| 16 MHz | 136 ms | 6 ms |
| 20 MHz | 110 ms | 5 ms |
| **24 MHz** | **84 ms** | **4 ms** |

O sigui: **la preparació d'una pàgina és ara 182 ms** (84 de cable i 98 de gir) contra els **662** de què es va partir, i la
d'una franja **7 ms** contra 24. **I el bus va a vint-i-quatre de fàbrica des de la 0.189.78**: el deu era una precaució de quan
el handshake no era clar, i el número que la substitueix està mesurat. `panel bus 16` hi torna si mai una pàgina surt ratllada.

**I l'última mica és la mida de la banda** (0.189.80): amb el cable a vint-i-quatre el gir és la meitat gran de la preparació
(98 contra 84), i el que el limita és que una banda de vuit files llegeix **quatre bytes** d'una línia de memòria cau de
trenta-dos. Amb una banda de **seixanta-quatre files** la línia s'aprofita sencera, i el preu és un buffer de recollida a part
de trenta-dos kilobytes a la PSRAM: la recollida i la tramesa deixen de ser el mateix tros de tres mil vuit-cents quaranta
bytes, que és el que obligava a bandes de vuit.

**Pendent de mesurar**: `gathering` d'una pàgina (s'espera **~50 ms**, i la preparació ~135) amb els dos estils.

Aquesta era la recepta que es va fer servir, i serveix per a qualsevol altra corba:

```
panel bus            →  diu a quants MHz va (deu de fàbrica)
panel flush burst
panel bus 20
splash hide
splash boot          →  el mateix `on the wire`, amb el rellotge nou
panel bus 24
splash hide
splash boot
panel bus 10         →  i enrere
```

El que s'espera: `on the wire` de la pàgina de **214 ms a ~110** (20 MHz) o **~90** (24). **Si el panell deixa de contestar o
la pàgina surt amb ratlles, el rellotge és massa alt per a aquest cablejat**: `panel bus 10`, o un reinici, i queda com era.

**I el que queda ja no és el gir sinó el cable**: 214 ms per a 259 200 B són **1,21 MB/s**, que és un deu megahertz
aprofitat al noranta-set per cent. La imatge ja no es pot girar més de pressa; l'única manera d'enviar-la més de pressa és
**pujar el rellotge del bus** (20 o 24 MHz, que és el que el driver de referència fa servir per a les dades), i això tallaria
els 214 en uns 110.

**I el `2bit` pinta de debò però amb els nivells mal posats**: la pàgina no llisca i el rectangle és el correcte, però el
vidre surt **notablement més fosc** (l'amo: *«la pantalla s'ha enfosquit notablement, no és negre, simplement més fosca»*).
Els quatre codis que s'envien no són els quatre nivells que el panell ensenya: el controlador té una **taula de colors**
(`BGVR`, 0x1250) per a aquest mode i el projecte no la sap encara. **Es queda aparcat**: mentre la pàgina no estigui lligada
al cable, mig byte per píxel només estalvia disset per cent i no paga una taula de colors endevinada.

**I el que l'emulador diu** —que és el model, no la placa: `kRowUs = 1100` mesurat, `kBusHz` de la fitxa, quaranta
microsegons per tros estimats—:

| estil | `du` de 64 × 64 | `gc16` de pàgina sencera |
|---|---|---|
| `rows` | **194 ms** | 1 516 ms |
| `burst` | **5 ms** | 515 ms |
| `2bit` | **4 ms** | 407 ms |

O sigui que **el coll d'una animació era el cable i no la tinta**: amb `burst` el frame baixa de 194 a 5 ms i el que queda
és la tinta de `du` (120 ms), que és el terra del panell.

**Què apuntar en tornar a la placa**:

| Què apuntar | On va |
|---|---|
| El **`du` de 64 × 64 amb `rows`** contra els 194 ms del model: si el número és molt diferent, el que està malament és `kRowUs` i no el driver | docs/50, docs/95 |
| El **`du` de 64 × 64 amb `burst`**: si baixa a l'ordre dels cinc mil·lisegons, la pàgina no llisca i l'animació torna a ser possible; si la pàgina surt desplaçada, el que falla és el prefix únic amb el CS aguantat i cal tornar a `rows` (mesurat l'1/11) | docs/50 |
| El **`du` de 64 × 64 amb `2bit`**: si la imatge surt amb quatre tons i no desplaçada, el format `IT8951_2BPP` de debò funciona en aquest panell; si surt brossa o només mig rectangle, es queda `burst` | docs/50 |
| El **`gc16` de pàgina sencera amb `burst` i amb `2bit`**, que és on l'estil hauria de guanyar de debò (1 516 ms al model) | docs/50, docs/75 |
| Si el tacte respon mentre una app anima amb `burst`: la mostra del tàctil és **una per torn**, i un torn de cinc mil·lisegons sí que pilla un gest | docs/50 |

---

## F · La LilyGO T-Koala (0.94.0)

La placa nova encara no ha passat per cap mà. Les tres coses que el firmware ja dona per fetes i que
s'han de veure al maquinari són la PSRAM, la targeta i el LED.

```
mem
caps
ls /sd
led
```

| Què apuntar | On va |
|---|---|
| `mem` diu `extra memory 4 095 of 4 096 KB usable, of 8 192 KB on the chip`; si diu `0`, el `BOARD_HAS_PSRAM` o el QSPI del `boards/ttgo-t-koala.json` no és el d'aquesta placa | docs/50, docs/75 |
| El **lliure real** del heap intern i de la PSRAM al prompt (els dos números de `mem`), que substitueixen els que el model hereta de l'ATOM i del Paper | docs/75, docs/85 (`Model::free_heap_bytes` i `Model::extra_free_bytes`) |
| `caps` diu `sd yes` amb una targeta posada i `ls /sd` en llista el contingut; si no, el mapa HSPI (CS 15, SCK 14, MOSI 13, MISO 12) s'ha de comprovar amb el peu de la ranura | docs/50 |
| `led` encén el verd de GPIO5 i el deixa apagar; el color no hi és i no és una avaria | docs/50 |
| La bateria: si es vol anunciar, primer cal **trobar el divisor** (el pin 25 és el candidat que diu la xarxa, sense confirmar) i mesurar la tensió amb un polímetre; fins aleshores `power.battery()` ha de dir `nil` | docs/50, docs/75 |

**La imatge d'aquest entorn és 2 286 000 B** (`firmware.bin`, 5/11) i la partició d'aplicació és la
de 2,5 MB de `partitions.csv`: 86,7 % ocupada. El disc de 1 441 792 B porta les apps que diuen `esp32` o
`ttgo-t-koala`.

---

## El panell, on va quedar (15/11, 0.189.83)

**El fulls E-11 d'aquest document expliquen com es va arribar aquí; això és el que hi ha.** Una pàgina sencera de 960 × 540 i
una franja de 48 × 540, amb la CPU a 240 mentre es pinta i el bus a deu megahertz:

| | preparació | tinta | total |
|---|---|---|---|
| **pàgina** (`gc16`, la primera o després d'una làmina) | **312 ms** | ~1 150 ms | 1,46 s |
| **gir de pàgina de text** (`du`, el que fa el lector) | **312 ms** | ~120 ms | 0,43 s |
| **franja** (barra, peu, cel·la) | **13 ms** | — | 13 ms |

I d'on surt cada cosa, per si algú ho ha de tocar:

1. **El gir de la imatge** (433 → 98 ms): les files s'ajunten en bandes, la imatge es camina amb punters i els dos formats són
   dues funcions. El que ho va desencallar no va ser una idea sinó **comptar instruccions al binari**.
2. **El cable** (259 → 214 ms): els esclats en comptes de fila a fila, i són el que el driver fa per defecte.
3. **La tinta** no s'ha tocat: és el terra del panell i el decideix la qualitat de cada pintada.

**El que queda obert, i no és a la feina feta**:

- **El bus a vint-i-quatre**: mesurat com a bo per als píxels (**259 → 84 ms** de cable) però **no es pot fer amb dos dispositius
  que comparteixin CS** (`spi_bus_add_device` reserva una de les tres línies del perifèric i la connecta al GPIO, i el segon
  li pren al primer). El camí és **CS per GPIO** amb els dos dispositius a `spics_io_num = -1`, com fa el fabricant, i amb
  `panel bus` per tornar enrere sense flaixar. Val uns 140 ms d'una pàgina de 1 460.
- **El `2bit`** pinta i no llisca, però **els quatre codis no són els quatre nivells** que el panell ensenya: la pàgina surt
  més fosca. Necessita la taula de colors (`BGVR`) i, mentre el cable no sigui el coll, no paga la pena.

## L'energia, el que ja s'ha mesurat (15/11, 0.189.87)

El primer número de tota la feina d'energia, i el que la va encaminar: **què fa el consol quan no hi ha res a fer**. Amb la
pantalla quieta i dos `stats` separats 72 segons (0.189.85, abans d'arreglar res):

| número | valor | què vol dir |
|---|---|---|
| torns | **69,5 per segon** | el bucle no dorm mai del tot |
| esdeveniments | **4 en 72 s** | no passava res de res |
| esperes esgotades | 99,9 % dels torns | cada volta és el topall de 10 ms |
| `queue.wait` | 9,8 ms per torn | el que s'espera |
| **feina per torn** | **4,5 ms** | el que es treballa, i no era ni el disc ni el pintat |
| `touch.read` | una crida per torn, **0 frames** | i 4,4 ms de mitjana, amb un mínim de 5 µs |

**El terç del temps despert se'n va anar a preguntar el tàctil per un dit que no hi era.** La causa: la línia d'INT —GPIO36—
estava configurada **sense cap pull**, i el xip la deixa anar entre marcs; el pin recollia soroll i l'ISR aixecava el flamenc
**quinze vegades per segon** sense cap frame al darrere. Cada avís fals costava els **vint intents d'un mil·lisegon** esperant
el bit d'estat.

Dos arreglos, tots dos mesurats:

1. **Pull-up intern** a la línia (0.189.86): els avisos falsos baixen de ~15 a **3,5 per segon**. La línia sempre caurà una
   mica —és un fil llarg dins d'una placa amb un panell que commuta—, i per això el segon arreglo és el que compta.
2. **Un avís sense frame costa dues lectures i una escriptura** (0.189.87): dos intents amb 2 ms entremig (el frame arriba uns
   3 ms darrere del flanc) i, si no hi és, s'escriu el zero d'estat **abans** de baixar el flamenc —sense aquesta escriptura la
   línia es queda baixa i el xip no torna a avisar mai, que és el toc que funciona un cop de 0.188.7—. De trenta
   mil·lisegons a mig.

**I la mesura de després, amb els dos arreglos (0.189.87, finestra de 146 s)**:

| número | abans | després |
|---|---|---|
| feina per torn | 4,5 ms | **0,59 ms** |
| `touch.read` mitjana | 4,4 ms | **368 µs** |
| **duty cycle** (feina × torns) | **31 %** | **5,7 %** |
| torns | 69,5 /s | 96,6 /s |
| avisos falsos | ~15 /s | 9,7 /s |

Els torns **pugen** perquè cada volta és barata: ara el bucle el limita l'espera de 10 ms i no la feina, que és exactament el
lloc on ha d'entrar el pas 1. I dels 5,7 % que queden, **3,7 punts són els avisos falsos**: deixar la línia neta fa que el xip
torni a caure —10 cops per segon— i cada un encara costa els 2 ms d'espera del segon intent. La següent mica, doncs, no és el
bucle sinó **treure aquella espera** (o un debounce a l'ISR), i després el pas 1.

**El que queda per fer, en ordre, i el que ha de dir cada pas**:

1. **Que la interrupció desperti la cua** (`push_from_isr` al PAL, l'ISR del tàctil i una de nova a les tecles, `rings()` i un
   sostre de 250 ms a l'espera): els torns han de baixar de ~70 a **~4 per segon**.
2. **L'escala de CPU** 240 a la feina · 160 de repòs · 80 passats dos minuts sense entrades.
3. ~~**La bacaina light** amb temporitzador de 40 ms que dobla fins a 1 s, desperta pel tàctil, les tecles i el rellotge, amb
   `power nap on|off`.~~ **Fet a la 0.190.63** (l'amo: *«[X] Light sleep instead of wait. Aplica lightSleep allá on puguis»*):
   `IPower::nap` amb les portes de cada placa (tecles, la línia del tàctil i la consola) i el commutador a la pestanya Battery
   (`cfg nap on|off`, `cfg.nap()`). **Tot això es llegeix al registre** (0.190.64): la línia de l'arrencada diu si la placa fa
   becaines, `a nap of N ms ended by …` surt cada cop que una tecla, el dit o la consola tallen una becaina, i `N nap(s) in a row,
   M ms asleep, and now something has happened` tanca cada tanda. **El que s'hi ha de mesurar**: (a) els **torns per segon** amb la placa quieta, que han de
   baixar cap a 1 i no quedar-se a ~70; (b) que **una tecla i un dit** tornin la placa en menys de cent mil·lisegons —el que
   es nota com un toc lent és aquest número—; (c) que **el que s'escriu al prompt mentre dorm no es perdi**, que és la porta que
   no es pot perdre; (d) la deriva de la bateria en mV/hora amb el commutador encès i apagat, que és l'única mesura de
   l'estalvi que aquesta placa pot donar (docs/50, docs/60).
4. **El panell a dormir** (`TCON_SLEEP`, i el rail) a la quietud llarga, i el **deep sleep amb tecles** quan no hi ha cap alarma.

**I el que no es pot dir sense mesurador**: els mA. Es pot mesurar el duty cycle (a sobre) i la **deriva de la bateria** en
mV/hora amb la placa desendollada, que és l'única cosa que aquesta placa pot dir de la seva pròpia gana.

## El xoc dins del `tlsf`, caçat amb canaris (20/11, 0.190.101)

El `StoreProhibited` de `run home_eink &` va tornar, i aquesta vegada amb nom: `EXCVADDR 0x0000000b`, `PC` dins de `tlsf_free` →
`block_absorb`, i la cadena de crides diu **què s'estava fent**:

```
savelineinfo → luaK_code → ...                      (el compilador de Lua creixent la taula de línies)
luaM_growaux_ → luaM_saferealloc_ → luaM_realloc_
counting_alloc → EspExtraMemory::resize → resize_raw → heap_caps_realloc
heap_caps_malloc_base ... tlsf_free                 ← aquí cau
```

O sigui: `home_eink` arrenca, el seu codi es **compila**, la taula de línies es fa gran i el `realloc` del bloc vell mor perquè **el bloc
que es dona té la capçalera trencada**. No és el compilador de Lua: és algú que ha escrit més enllà del que va demanar.

**Les tres xarxes que hi ha ara al build** (0.190.101):

- **els canaris de la memòria extra** (`LUNOK_MEMORY_GUARDS`, a `lib/pal_esp32`): cada bloc que surt de la porta porta una capçalera de
  trenta-dos bytes (marca, marca de mida, mida) i una cua de setze (marca, mida, complement), i les dues es comproven **al `release` i al
  `resize` d'aquell bloc**. Un bloc amb la cua trencada **no es dona i no es mou**: es deixa anar i el registre diu la mida i el byte. És
  el mateix moment en què abans es moria sense dir res.
- **el verí del `multi_heap`** (`CONFIG_HEAP_POISONING_COMPREHENSIVE`) i **el protector de la pila** (`CONFIG_COMPILER_STACK_CHECK_MODE_STRONG`),
  per a un forat que no vingui de la porta de la memòria extra.
- **una ordre al prompt, i només en aquest build**: `heapguard <bytes>` arma un **watchpoint de maquinari** (`esp_cpu_set_watchpoint`)
  damunt de la cua del següent bloc d'aquella mida, i llavors el xoc **no és a la víctima sinó a l'assassí** —el `PC` i la pila de qui hi
  escriu—; `heapguard off` el desarma. **La comanda no existeix a les bandes sense canaris** (0.193.1): no surt a `help` ni al tabulador,
  perquè una ordre que només sap dir «aquest build no en té» no és una eina.
- **i `mem check`**, que camina els dos munts amb `heap_caps_check_integrity` i diu quin dels dos és trencat. **Aquesta no és dels canaris
  i és a totes les bandes** (0.193.1): un munt trencat es mira igual amb canaris que sense, i per això viu a `mem`, al costat de
  `ram in use` i `largest block`.

**El que s'ha de veure a la placa**: una línia `[MEMORY] guard: the tail of a N B block at 0x… is broken at byte +M …`. Amb aquesta `N` es
torna a arrencar amb `heapguard N` i el xoc següent dona l'escriptor. **El preu d'aquest build**: trenta-dos bytes per bloc i una còpia a
cada `resize`; `mem` ensenyarà una mica més de memòria per bloc i el disc no canvia.

**I per això no és el build de cada dia** (0.193.1, l'amo: *«Deixa el maxim de ram per les radios»*): el forat que aquests canaris van
caçar està tancat i la RAM d'aquesta placa és per a les ràdios. `-DLUNOK_MEMORY_GUARDS=1` torna a encendre'ls —i torna a fer existir
`heapguard`— el dia que calgui, i mentrestant el camí dels canaris es continua compilant a cada canvi amb
`PLATFORMIO_BUILD_FLAGS="-DLUNOK_MEMORY_GUARDS=1" pio run -e lilygo-t5s3-idf`, que és com es va comprovar la 0.193.1.

## `Interrupt wdt timeout on CPU0` a la Paper, i on era (4/12, 0.200.65)

El que la placa va dir, després d'una pintada de 641 ms:

```
[D][PANEL] LUTAFSR 0000 1714 ms after the paint
[I][PANEL] a page held the engine 1714 ms
[D][GLASS] flush a2 641 ms (burst)
Guru Meditation Error: Core  0 panic'ed (Interrupt wdt timeout on CPU0).
Core  0 was running in ISR context:
EPC1    : 0x40157aab     Backtrace: 0x40085063 … 0x40097c08
```

**Llegit amb l'ELF del build (`addr2line`), les dues adreces que compten són `0x40085063` = `_xt_medint2` —el vector de les
interrupcions de nivell 2 i 3— i `0x40157aab` = els primers bytes de `uart_hal_write_txfifo`**, que és el que el gestor del port
sèrie crida per omplir la FIFO. O sigui que el que va petar no era el codi que treballava: era un **gestor d'interrupció de
nivell 2/3 del port sèrie**, i el watchdog d'interrupcions —que només s'alimenta del **tick de FreeRTOS a la CPU0**— havia
caducat abans. La regla que se'n treu: **el lloc d'un `Interrupt wdt timeout` no és el culpable, és el primer codi que corre
quan les interrupcions tornen**.

**I per què era de nivell 2/3**: `uart_driver_install(..., intr_alloc_flags = 0)` fa que la IDF triï **qualsevol de l'1, el 2 o
el 3** (`ESP_INTR_FLAG_LOWMED`, `intr_alloc.c`), i a la Paper el nivell 1 és ple. Dues coses van amb això: un gestor de nivell
2/3 **emmudeix el tick** (nivell 1) mentres corre, i `portYIELD_FROM_ISR` deixa de ser legal allí. Es demana **nivell 1** amb la
bandera explícita (`ESP_INTR_FLAG_LEVEL1`, més `ESP_INTR_FLAG_IRAM` quan `CONFIG_UART_ISR_IN_IRAM` hi és), i si el nivell 1 no
tingués lloc es queda el que hi hagi i **es diu** —una placa sense port sèrie no es pot ni diagnosticar—.

**El que s'ha de mirar la propera vegada**: les vint línies de registre **abans** del `Guru`, i si hi ha una línia
`[POWER] cpu … from …` entremig. El `wait_cpu("a paint")` baixa el rellotge abans de cada pintada, i una pintada que a 80 MHz
tria tres vegades el que costa el *gather* és temps en què el món extern pot arribar tard.

## Què **no** cal mesurar encara

- **La velocitat de mostra del tàctil**: contar frames amb el dit (E-6). El marc ja està mesurat.
- **El desgast de la flash**: només té sentit amb el sistema escrivint de debò cada dia.
- **L'autonomia**: es dedueix del consum i la bateria, i no es promet fins que el consum estigui
  mesurat amb el mesurador USB (docs/75).

## Com s'apunta un número al document que li toca

1. Es copia la fila a la taula del document destí, amb **«mesurat a la placa el <dia>»** i **amb què**.
2. Si el número **contradiu** el que deia el document, es canvia el document i s'apunta la
   contradicció en una línia (què deia, què diu el maquinari, per què).
3. La fila d'aquest full es marca com a feta o s'esborra: aquest full només té coses per fer.

## El vidre com a vídeo: seixanta imatges per segon, i quantes en queden (0.190.133)

**La pregunta de l'amo**: *«Mes cosetes per la pantalla eink! Vull que facis possible això dels 60hz»*, amb l'exemple
`epd_60fps_probe` del fabricant. La resposta, mesurada a la placa amb `tools/epd_video_probe` (un projecte germà que no arrenca
lunokOS), en quatre números:

| què | número | com |
|---|---|---|
| un frame de 540 files pel cable, a 24 MHz | **12 910 µs** | DMA, sense contingut: 77 imatges per segon |
| el mateix frame amb el motor a sobre | **17,2 ms** | 58 imatges per segon |
| un dibuix nou | cada **17 frames** | 2 de reset + 15 d'empenta, unes 3,4 imatges per segon |
| la porta de cada fila | **2 µs** | quinze files fan 30 µs de camí, i el camí del panell és 13,5 µs |

**Per què el waveform d'epdiy no hi pot arribar**: la forma d'ona d'aquest panell té **22 fases pel `du` i 38 pel `gc16`**, i cada
fase envia **el frame sencer**; a 12,9 ms per frame això són 276 i 477 ms. No és el cable ni el DMA —el camí de sortida ja és el
LCD_CAM amb `gdma`—: és que la tinta necessita moltes passades per moure's, i el drive directe el que fa és **posar la informació
de cada passada en un sol frame** (dos bits per píxel: `0` no fer res, `1` cap al negre, `2` cap al blanc) i repetir-lo.

**El que costa i el que trenca**: el reset ha de ser **per píxel** (dues empentes cap al rail del qual ve el píxel, com el
`kFastToBlack = {2, 2, 1, 1, 1, 1}` d'aquest projecte) i no de tota la pàgina, o la imatge parpelleja cada cicle. I el frame que
s'envia quinze cops ha de viure a la **RAM interna**: el DMA no llegeix la PSRAM, i la còpia de 129,6 KB per frame costava 7,5 ms
dels 20 que trigava. **I el preu de tot plegat és el que el fabricant ja diu al seu README**: la imatge és de dues tintes (no hi ha
grisos) i el drive directe deixa el fantasma que el `gc16` del nucli esborra.
