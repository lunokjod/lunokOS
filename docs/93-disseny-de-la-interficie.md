# 93 · El disseny de la interfície: en mil·límetres, mai en píxels

Aquest full és la norma de mida i de contrast de tot el que es pinta en aquest projecte, sigui un control del nucli, una
targeta del sistema o una pàgina d'una app. Neix d'un retret de l'amo que ja s'havia repetit massa:

> *«Fes els modals d'error de Lua amb un text mes gran, tot en general ho fas amb text molt petit perqué mires la resolució de
> pantalla i no tens en compte el tamany, sempre fas botons massa poc alts, els textos massa petits i tens els nassos de posar
> text petit i gris clar... Fes el favor de crear les normes necessaries sobre el disseny d'interficies adequat per aquest
> projecte i aquest tipus de pantalles, **tingues sempre el tamany físic de la pantalla com a referència, mai la resolució**.»*

## 1. La regla, en una frase

**Tot el que una persona mira o toca es mesura en mil·límetres; els píxels són la unitat de la implementació i no la del
disseny.** Un text «que hi cap» no és un text que es llegeixi, i un botó «que es veu» no és un botó que un polze trobi.

## 2. La conversió d'aquestes pantalles

Les pantalles del projecte són de **540 × 960 píxels i 4,7 polzades de diagonal** (T5S3 i M5Paper), o sigui:

| | |
|---|---|
| diagonal | √(540² + 960²) = **1 101 px** |
| densitat | 1 101 / 4,7 = **234 ppp** (dpi) |
| **píxels per mil·límetre** | **9,2** |
| un píxel | **0,108 mm** |

Quan una placa nova no sigui aquesta, **es torna a calcular aquesta taula** (diagonal i polzades del full de dades, docs/50)
abans de triar cap número. El que no es fa mai és heretar els píxels d'una altra placa.

## 3. Les mides mínimes (a 9,2 px/mm)

| Què | Mínim | Recomanat | En píxels (mínim) |
|---|---|---|---|
| **Una cosa que es toca** (tecla, fila, cel·la) | **7 mm** d'alt | **9 mm** | **65 px** (mínim) · **83 px** (recomanat) |
| Amplada d'un botó de paraula | 20 mm | 24 mm | 184 px · 221 px |
| **Text que es llegeix** (alçada de caixa alta) | **2,5 mm** | 3 mm | **23 px** → la font 5×7 a **escala 4** en fa 28 |
| Títol d'una pàgina o d'una targeta | 3,5 mm | 4 mm | 32 px → **escala 5** en fa 35 |
| Marge del vidre a una cosa que es llegeix | 3 mm | 4 mm | 28 px · 37 px |
| Aire entre dos textos | 2 mm | 3 mm | 18 px · 28 px |
| Gruix d'una línia decorativa | — | 1–2 px | (l'única cosa que sí que es compta en píxels) |

**L'escala 2 del sistema (14 px = 1,5 mm) no és text: és una taca.** No s'usa per a cap paraula que una persona hagi de
llegir, ni en una targeta d'error, ni en un peu, ni en una llista. L'escala 3 (21 px = 2,3 mm) només val per a una línia
secundària que acompanya una de gran; mai per al missatge principal.

Les escales són les de `font::Face::height` amb la font 5×7: **alçada de caixa alta ≈ 7 × escala píxels**. Amb una font del
disc (T5S3) la relació és la del `font_line_height`, i el que mana és la mateixa mesura en mil·límetres.

## 4. El contrast: el gris clar no és per a les paraules

Aquest panell té **setze nivells i cap color**. El que es llegeix és **tinta 0 sobre paper 15** (o 15 sobre 0 a la pàgina
fosca); la resta de nivells són per a les línies, els fons i les vores.

- **Cap paraula en un nivell entremig.** Un text gris sobre paper, a aquesta mida i amb el dithering d'un `gc16`, és una
  textura i no una lletra: l'amo ho va dir amb totes les paraules —*«tens els nassos de posar text petit i gris clar»*.
- Un text que no és el principal es fa **més petit d'un esglaó o més curt**, no més clar.
- Una vora, una línia de separació o un fons poden ser grisos (nivells 4–11), i és l'única cosa que hi pot ser.
- **L'excepció és la pregunta d'un `ui.selector`**, i no és una excepció sinó el disseny del control: el sistema la pinta **en el to
  `dim` i més petita** i la resposta en tinta, «two faces and not a third colour» (docs/90). **Una app no fa la seua variant**: si
  aquest to s'ha de canviar, es canvia al control i ho veuen totes les apps alhora. Ho vaig fer malament al Layout del lector
  (posava `dim = 0` als camps) i l'amo ho va trobar de seguida: *«perqué no son iguals als desplegables UI que ja existeixen?»*.

### 4.1 Les targetes: el paper el neteja el control

Una **targeta** (`ui.picker`, `ui.menu`, el diàleg del nucli) es pinta damunt del que hi havia, i una passada ràpida deixa
quasi un terç d'allò que tapava: el cos de la targeta sortia **gris** i les paraules de sota s'hi llegien a través. Vist al
vidre l'11 de desembre en tres apps alhora (el rellotge, l'agenda i el tauler de la vida) i amb el text del menú en to `dim`
(la trampa de la lletra grisa, un altre cop).

- **La targeta es pinta amb la passada que deixa cada nivell on toca** (`gl16`: un parpelleig, i la tinta exacta) i **diu que
  la seua tinta és seua**, o sigui que la qualitat de la pàgina de sota no la pot rebaixar (`mark_box` amb `named`).
- **Cap app no ha de rentar el paper abans de posar-hi una targeta**: el lector ho feia amb un `ui.rect(..., 'gc16')` i ja no
  cal; una app que ho fa és una app que fa la feina del control.
- **I una paraula d'una targeta no es talla mai amb punts suspensius**: baixa d'un esglaó de lletra fins que cap a la seua
  casella (el `picker` ja ho feia; des de l'11/12 el `menu` també). La llista de comandes del `shell` sortia `cat h… C…`.

## 5. Les portes: sempre hi ha una tecla de tornar

**Tota pàgina que s'obre des d'una altra porta la tecla de tornar a dalt a la esquerra**, amb la icona `back` del sistema
dins d'una tecla de 9 mm i el títol al costat: és la forma que tenen l'Agenda i el Handwrite i la que una persona busca
quan s'ha ficat en un lloc. Un gest llarg, una fregada o una icona dibuixada a mà no són una porta: no es veuen.

> *«i perqué no hi ha botó de "back" stadard ¿?»* — l'amo, trobant-se dins d'una llista del lector sense cap manera de
> tornar que no fos un gest que només sabia qui l'havia escrit.

El que això vol dir per a una pàgina:

- **La capçalera fa 9 mm**: la tecla és un `ui.button` de 84 × 84 amb `icon = 'back'`, i el títol un `ui.label` a escala 4 que
  s'hi posa al costat (`open_a_head` de [apps/reader/lists.lua] és la forma que es copia).
- **El ganxo només deixa dit què s'ha demanat** i la feina es fa al torn de l'app (docs/30, docs/90): tornar és tancar la
  pàgina i tornar a fer la de sota, i això no es fa dins d'un `on_click`.
- **La tecla no toca ni la vorada del vidre ni la barra del sistema**: 16 px de marge a l'esquerra i 12 px d'aire a sota de la
  barra, com la capçalera de l'Agenda. Una clau enganxada a la vora es veu escapçada, i una que toca la barra fa que un dit que
  apuntava a la fletxa entri a la barra i la pàgina es refaci a sota dels controls.
- **El contingut comença després de la capçalera**, no a sota seu: 12 + 84 + 8 = 104 px (11 mm) és el que es descompta.
- **I si la pàgina es tanca, el que hi havia a sota es torna a fer sencer**: `ui.rect` i unes paraules són tinta al vidre i no
  controls, o sigui que el que hi havia queda. Una pàgina que no cobreixi tota la superfície ha de rentar-la (`ui.clear`).

## 5 bis. Els fitxers s'obrin des de `Files`, i una targeta fa la mida d'un dit

- **Cap app no té una entrada `Open`** (1.1.67, l'amo: *«Cap aplicació ha de tenir "Open", es fa sempre a través de "Files"»*).
  El gestor de fitxers és qui té la llista, el doble toc i el permís de caminar l'arbre, i una app que s'obri un fitxer per la
  seua compte és una segona porta al mateix lloc. L'editor tenia `File → Open` obrint la mateixa targeta de camí que el
  `Save as`, i ja no hi és: **`New`, `Save`, `Save as` i `Close`** (docs/40).
- **Una targeta que demana un camí no pot ser un text de taca ni una tecla de sis mil·límetres**: la de l'editor tenia el títol a
  **escala 2** —el que aquest full diu que és una taca— i dos botons de **56 px**, i l'amo la va trobar *«petita, horrible i mal
  dibuixada»*. El que es fa ara és comptar les quatre coses de la taula d'aquest full: **títol a escala 5** (35 px), **camp de
  nou mil·límetres** (81), **botons de nou** (81) i **marge de quatre** (24), amb **dos píxels** de marc i el parell de tons de
  sempre (tinta fora, paper dins).
- **I la targeta té graons, perquè el vidre no sempre en té l'espai**: amb el teclat de la banda de mà a la T5S3 la vista d'una
  app baixa a **136 px**, i una targeta d'alçada fixa hi quedava mig fora. Els graons són, en este ordre, els botons al mínim de
  **set mil·límetres**, **sense títol**, i els marges de vuit i de dos píxels: cada graó diu el que lleva, i el mínim de set no
  es baixa mai.
- **`Save` no mostra res**: guarda on el document ja és i la línia de baix ho diu. Només la pàgina que no té nom pregunta on va,
  perquè no hi ha cap lloc on escriure-la (l'amo: *«Save no mostra res, guarda i punt»*).

## 6. Com es comprova (i això és el que faltava)

1. **La captura és a 1:1.** L'emulador amb `--gui-scale 1` dona el píxel del vidre; una captura de la finestra és el que veu
   el panell, sense escalar. Mirar-la reduïda enganya: **no es jutja una mida amb una imatge reduïda**.
2. **Es mira a la mida del paper.** Un retall de 540 px d'ample imprès o mostrat a 5,8 cm és el que la persona tindrà a les
   mans; si en aquesta mida no es llegeix, al vidre tampoc.
3. **El dit, no el píxel.** Un botó es dona per bo quan un dit el troba sense mirar: 9 mm. Si l'emulador l'ha de clicar amb el
   cursor a la coordenada exacta, el botó és massa petit.
4. **El cas de la suite mira la tinta i no l'aspecte.** On hi hagi un cas, que mesuri l'alçada del text i del botó en píxels
   amb la taula d'aquest full, no que «hi sigui».

## 7. El que ja està malament i s'ha d'anar corregint

- **La targeta d'error de Lua** (`kernel::app_error`, feta la 1.1.50): era a escala 2 (14 px) amb un botó de 52 px. Ara és
  a **escala 4** el cos i **5** el títol, amb el títol partit per l'amplada, i el **Dismiss de 9 mm** (81 px). És la
  referència del que aquest full demana.
- **El peu d'una pàgina, les llistes i les targetes del sistema**: es repassen amb aquesta taula quan es toquin; cap d'ells
  ha de quedar per sota del mínim.
- **Les apps**: `apps/brokenapp` i les que tenen botons propis són el lloc on es veu de seguida si una pàgina és massa
  menuda, perquè tots els seus botons són de la mateixa mida.
- **El GPS** (0.1.12, l'amo: *«fes la lletra de l'app GPS més gran, els botons són ridículament petits i hi ha text en gris i
  PETIT»*): la pàgina tenia marge d'1,5 mm, el subtítol i el peu a **escala 2 en gris**, els números a escala 3 en gris i un
  commutador de **4,8 mm**. Ara és la referència de com es fa: **28 px de marge**, tota paraula a **escala 4 en tinta** (0 sobre
  15), el commutador de **84 px (9 mm)** amb la paraula a escala 4, i els números repartits en tres línies curtes perquè a
  escala 4 el vidre només en té vint de lletres. **Els números dels satèl·lits del mapa del cel s'han tret**: a la mida que es
  llig, deu damunt d'un cercle de dinou mil·límetres eren una taca damunt d'una altra, i el que aquell dibuix ha de dir —on el
  cel és buit— ho diu el disc (ple i amb anell el que compta per a la posició, menut el que no) i el to del senyal.

### 7.1 El que s'ha trobat l'11 de desembre (i encara hi és)

- **La vida: la pàgina es repinta damunt de la targeta.** Amb el menú de la velocitat obert, les tres ratlles d'ajuda del
  tauler tornen a pintar-se **per sobre** del paper de la targeta; la causa és que una targeta no té buffer propi i un germà
  que es repinta després n'esborra la tinta. És del compositor (`compose_tree`, `damage_add`), no de l'app, i s'ha d'arreglar
  amb compte: el que demana és que el que una targeta tapa no es torne a pintar mentre és a dalt.
- **El `mastermind` i l'agenda**: el títol de la pàgina d'ajustos del Mastermind va en to `dim` (tinta 8) i les dues línies
  d'ajuda també —això és exactament el text gris que aquest full prohibeix—, i **ni el formulari de l'agenda ni els ajustos
  del Mastermind tenen la tecla `back` de dalt a l'esquerra**: tenen un botó de tornar a baix (Mastermind) o només `Cancel`.

## 8. On és escrit al codi

- `lib/kernel/src/app_error.cpp`: `kPxPerMm = 9` i totes les mides derivades d'ell (`kMargin`, `kButtonW`, `kButtonH`), amb
  el comentari que diu per què.
- La resta del nucli: `ui.cpp` (`kMaxGridItems`, els botons de la pàgina), `bar.cpp` (les 48 files de dalt), i els fulls
  `docs/92` (el que es va aprendre del projecte vell) i `docs/30` (els controls de l'API de Lua).
