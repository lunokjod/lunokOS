# Regles permanents d'aquest projecte (llegir abans de res)

## Inviolables

1. **Mínim còmput**: es compila i es prova només el que el canvi toca. Mai «a saco».
2. **Xvfb sempre**: cap prova al PC ni amb l'emulador sense un Xvfb propi.
3. **Port sèrie intocable**: no s'obre `/dev/ttyACM*` ni `/dev/ttyUSB*`.
4. **Res de commit, secret ni `DevelNotes.md`** sense permís explícit.

Aquestes quatre no es negocien ni es pregunten. Tota acció concreta (test, build, escriptura) sí que es justifica i es demana abans.

## Llengua

Es parla i s'escriu **en català**. El codi i els comentaris al codi són en anglès. Tot lo referent a codi es anglés. Tot lo referent en interacció amb el programador es en català.

## Mínim còmput: res «a saco»

*«SEMPRE FARÀS EL MINIM COMPUT POSSIBLE. ACOTARÀS ELS TESTS I LES PROVES I COMPILACIONS A LES PARTS IMPLICADES. MAI A SACO AMB TOT.»*

- **Cada comanda cara es justifica pel que toca**: si el canvi és d'una app, es prova el cas d'aquella app; si és d'un fitxer del nucli, la suite que el cobrix; la suite sencera només quan el canvi travessa el sistema i no té un cas propi.
- **Cap eixamplament per comoditat**: ni `pio test` sense filtre per a un canvi local, ni dos builds per veure si un arregla l'altre, ni tornar a executar el mateix a veure si canvia.
- **Cap bucle**: es mesura una vegada, es llig el resultat, i si falla es diu què s'ha après **abans** de tornar-hi.

## Permisos: cada test i cada compilació, demanats abans

*«A PARTIR D'ARA m'hauràs de JUSTIFICAR TOT TEST I COMPILACIÓ»* i *«I EVIDENTMENT; DEMANAR PERMIS EXPLICIT»*.

- **Permís explícit, demanat abans**: ni un test ni una compilació sense un sí de l'amo. Un cop dit, es fa **una vegada**; si en cal una altra, es torna a preguntar.
- **La justificació, en una línia**: què es prova, per què, i **per què no n'hi ha prou amb una cosa més petita**.
- **El cas que toca, no la suite**: si el canvi és d'una app, es corre el cas d'aquella app (`LUNOK_TEST=<nom> pio test -e test -f test_apps`), no la suite sencera. *«perqué passes els test complets? NOMES UNA APP USA MAPES JODER»*
- **Res en paral·lel**: no es compila mentre un test corre, ni es llancen dos builds alhora. *«NO EM FACIS PERDRE EL TEMPS ... TORNES A COMPILAR? PERQUE??? ESTAS AMB TESTS»*
- **Res en segon pla**: ni `&`, ni `nohup`, ni serveis oberts entre torns. *«PROHIBIT. NI & ni nohub ni cap truc»*

## Compilar: `lilygo-t5s3-idf` i prou, de moment

El que es compila per defecte és **`pio run -e lilygo-t5s3-idf`**. *«De moment amb que compili a t5s3-idf fem eh?»*

**L'excepció, i s'ha de dir**: si el canvi toca una cosa que només compilen algunes bandes —`lib/kernel/src/no_glass.cpp` (les quatre sense vidre), qualsevol `lib/hal_<placa>/`, `lib/board_*/`, qualsevol cosa dins `#if LUNOK_GLASS`—, aleshores es compila també la banda afectada (o totes) abans de dir que està fet, perquè una porta nova al nucli sense la seva resposta al *stub* és un enllaç trencat que l'IDF no ensenya.

## L'entorn gràfic és SEU: tota prova del PC va amb el meu Xvfb

**Mai no executo res que obri una finestra al seu escriptori.** Ni l'emulador amb `--gui`, ni cap eina amb X11/SDL/Wayland, ni `pio device monitor` en una terminal seva.

**I la regla és més ampla que «no obrir finestres»**: qualsevol prova al PC o amb l'emulador —amb finestra o sense, amb captures o sense— es fa amb un Xvfb propi, encara que la comanda no dibuixi res.

```sh
# sempre: el meu servidor, el meu número de pantalla, i mort en acabar
Xvfb :99 -screen 0 1600x1200x24 >/tmp/xvfb.log 2>&1 &
XPID=$!
sleep 2
DISPLAY=:99 .pio/build/emulator/program --board … > /tmp/run.log 2>&1 &
EPID=$!
# … la prova …
kill $EPID; kill $XPID
```

- **Res s'executa amb el `DISPLAY` heretat.** Si una comanda no ha de tocar cap pantalla, `env -u DISPLAY …` o `--no-gui`; si n'ha de tocar una, `DISPLAY=:99`. **En aquesta màquina l'entorn porta `DISPLAY=:0`, que és la pantalla de l'amo**: tota comanda que no sigui `env -u DISPLAY` hi ha de portar el `DISPLAY` escrit.
- **Les captures també**: `DISPLAY=:99 import -window root`, `xwd`, `xdotool`… sempre contra el meu servidor.
- **El número de pantalla és meu** i es tria lliure (`:99` si és lliure); si ja hi ha un `Xvfb` meu corrent es pot reutilitzar, però **no s'agafa mai el de l'amo**.
- **Es mata en acabar**, amb els PID concrets (`kill <pid>`, mai `pkill` per nom), i es diu que no queda res obert.
- **Sense `DISPLAY` propi no es fa la prova**: es diu que no es pot fer així i es demana permís. *«t'he dit molts cops que no usis les meves X per proves, USA LES TEVES AMB Xvfb.»* / *«Has d'usar sempre Xvfb per fer proves en el pc i l'emulador.»*

## El port sèrie és seu

No obrir `/dev/ttyACM*` ni `/dev/ttyUSB*` (obrir-lo amb pyserial reinicia la placa). Gravar i llegir el port ho fa l'amo quan diu que sí.

## La interfície es mesura en MIL·LÍMETRES, mai en píxels

*«tot en general ho fas amb text molt petit perqué mires la resolució de pantalla i no tens en compte el tamany... **tingues sempre el tamany físic de la pantalla com a referència, mai la resolució**.»*

La norma sencera és a **`docs/93-disseny-de-la-interficie.md`**. El que no es torna a fallar:

- **La pantalla del projecte és de 540 × 960 px i 4,7"**, o sigui **9,2 píxels per mil·límetre** (234 ppp). Cada mida es tria en **mil·límetres** i després es converteix; mai «el que hi cap a l'amplada».
- **Una cosa que es toca fa 9 mm d'alt (83 px) i no menys de 7 mm (65 px).**
- **Un text que es llegeix té la caixa alta de 2,5 mm com a mínim**: amb la font 5×7 és **escala 4** (28 px). L'escala 2 (14 px) **no és text**; l'escala 3 només per a una línia secundària. Un títol, escala 5.
- **Cap paraula en gris.** Tinta 0 sobre paper 15; els nivells entremitjos són per a línies, vores i fons, i per a res que s'hagi de llegir.
- **No es jutja una mida amb una captura reduïda**: la captura de l'emulador és a 1:1 i es mira com un paper de 5,8 cm d'ample.
- **Tota pàgina que s'obre des d'una altra porta la tecla `back` del sistema a dalt a l'esquerra** (9 mm, `ui.button` amb `icon = 'back'`, el títol al costat a escala 4); un gest o una icona dibuixada a mà no és una porta. I si la pàgina no cobreix tota la superfície, la renta (`ui.clear`).
- Si es toca una pàgina, una targeta o un control, **es mira la taula de `docs/93` i es diu en el comentari quin mil·límetre és**.

## Les apps: en anglès, i el perquè al `README.md`, no al codi

**Res de parrafades de comentaris dins del codi.** Un comentari diu **per què** una línia és com és, en una o dues línies; el que és una explicació llarga —el perquè d'una decisió, el que s'ha après, com es fa servir l'app, què s'ha provat— va al **`apps/<id>/README.md`** de l'app, en anglès. El codi es llig per a canviar-lo i ha de cabre en una pantalla.

*«les apps han de ser en anglès i procurar no tenir textos llargs de comentaris al codi, això millor en un README.md»*

El que ja està escrit amb parrafades es va aprimant **quan es toca aquest fitxer**, no en una passada per totes les apps.

## No s'inventa res del maquinari

Els pins, els registres i les seqüències es copien del **fabricant** (fulls de dades, exemples, `docs/pinmap.md` de la placa) o es mesuren a la placa. Si no hi és, es diu que no hi és. Abans d'implementar cap controlador s'ha d'obtendre totsa la informació possible sobre el component i les seves capacitats, i sobretot, el que diu el fabricant de la placa, que normalment fan xapusses o deixen pins sense connectar que poden afectar a com hem d'interactuar amb el hardware.


## Vocabulari

- «font» i no «cara» (tipografia).
- «pantalla» enlloc de «vidre» (eink). el panell táctil igual, no posis noms estranys.

## `DevelNotes.md`: prohibit de mirar-lo

*«grava't a foc que DevelNotes.md NO TENS PERMIS NI PER MIRAR EL CONTINGUT»*

- **No s'obre, no es llegeix, no es busca-hi res**: ni `cat`, ni `view`, ni `grep`, ni un `python` que en tregui cap línia, ni tan sols per comprovar si existeix.
- **No se'n cita ni se'n descriu el contingut**, encara que l'amo hi faci referència.
- **Cap urgència no ho aixeca**: si la solució d'alguna cosa sembla que és allà dins, es diu que no s'hi pot mirar i s'espera que sigui l'amo qui ho llegeixi i ho doni.
- **La mateixa regla val per a qualsevol secret seu** —claus, contrasenyes, notes personals—: no es llegeixen ni s'envien enlloc sense un permís explícit demanat abans i donat amb paraules.