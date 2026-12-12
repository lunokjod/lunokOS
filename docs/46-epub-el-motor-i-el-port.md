# 46 · L'EPUB: el motor del paper i el port a aquest sistema

Aquest document és el **pla** de portar el lector d'EPUB de `OLD/PaperOS` a aquest sistema, i la
referència de cada peça mentre es fa. No és un resum: és la llista de funcionalitats, una per una,
amb l'ordre en què s'han de fer i amb el que li falta a aquest sistema per a cada una.

Es llegeix així: la **§2** diu què hi ha al paper (fitxer a fitxer i amb quines crides); la **§3**
és la llista numerada —`A1`, `B3`, `C7`…— i és la que mana; la **§4** compara els dos maquinari i
les dues màquines de Lua; la **§5** és l'ordre de les fases, un commit per fase.

## 1 · Les dues meitats

L'EPUB del paper **no maqueta res**: demana al sistema la pàgina ja composta i la pinta. El
repartiment, que és la decisió de l'amo del 23/10 (*«veig que implementar en lua el lector d'epub
dona problemes... fem-ho com amb les imatges, un render a un canvas»*), és:

| Meitat | Què fa | On viu |
|---|---|---|
| **El motor** | obre el ZIP, llegeix l'XHTML, mesura les paraules, decideix on va cada línia i compon la pàgina en un canvas | C++ del sistema (`src/core/`, `src/system/`) |
| **El producte** | el prestatge, l'índex, els menús, el peu, la posició de cada llibre | l'app de Lua (`pos_launch.lua`, 3 959 línies) |

El contracte entre les dues meitats, que és el que aquest port ha de respectar:

```
paperos.epub.open(unit, path) → book
book:chapter(href) → bytes              infla UN capítol a la PSRAM
book:measure(from, w, h, opts) → next   compta una pàgina sense pintar-la
book:page(from, w, h, opts) → surface, next, hasPicture, used, levels
book:close()
surface:draw(x, y) / width() / height() / free() / save(path)
```

**I una pàgina diu d'on ve cada cosa** (1.1.48): every `Item` of the plan carries the byte of the chapter it came from (`at`) and
the box of it —`w` and `h`, which a word did not have until now—, o sigui que el que hi ha pintat es pot tornar a preguntar: quina
paraula hi ha sota un dit (`epub.word`), quin tros del llibre és un subratllat, i quines línies són les del full d'abans. **I el
tokenitzador dona els noms dels llocs** (`id` de qualsevol etiqueta i `name` d'un `<a>`), amb el byte del seu `<`: és el que fa que
un índex caigui on ha de caure i que una nota al peu tingui on anar (`epub.anchor`), que fins ara no existia i per això el lector
llença el `#fragment` de l'índex.

**La posició de lectura és un byte dins del capítol.** No és un número de pàgina: una pàgina és
`page(from, …)` i torna `next`, i el que es desa per llibre és `(capítol, byte)`. Per això el
tokenitzador dona l'offset de cada paraula i per això `measure()` existeix.

## 2 · Què hi ha al paper, fitxer a fitxer

| Fitxer | Línies | Què fa |
|---|---|---|
| `src/core/zip_archive.{h,cpp}` | 130 + 508 | El **contenidor ZIP**: recorregut del final (EOCD), directori central, capçalera local per entrada, stored (0) i deflate (8), `find` per nom, `extract` amb un bloc del qui crida. Refusa per nom: ZIP64, xifrat, mètodes que no siguin 0 o 8, noms de més de 127 B, entrades de més de 2 GB, i un deflate més gran que el seu contingut (bomba). |
| `src/system/storage_zip_source.h` | 84 | L'adaptador entre el ZIP i la memòria del sistema (`readChunk` en trossos de 512 + 1). |
| `src/core/epub_html.{h,cpp}` | 242 + 773 | L'**XHTML d'un capítol, paraula a paraula**: el byte de cada paraula, el bloc que l'obre, les entitats (inclosa la Latin-1), `script`/`style`/`head`/comentaris sencers fora, `<br>`/`<hr>` com a tokens, les imatges amb el costat on floten, `b`/`i`/`sup`/`sub` amb comptador de profunditat, `<pre>` i els marcadors de taula (`<td>`, `</td>`, `</tr>`, `</table>`). |
| `src/core/epub_layout.{h,cpp}` | 105 + 836 | **Una pàgina composta dins d'un canvas**: el llomall en píxels, la cara de cada bloc, l'aire abans de cada bloc, la sagnia de cita i de figura, el peu de figura centrat, les imatges flotades amb bandes perquè les paraules les envoltin, `<hr>`, les **taules com a reixa** (columnes comptades amb una sonda sobre el mateix capítol), i el final de pàgina que mai no parteix una imatge ni una fila. També el **mode mesura**: la mateixa aritmètica sense tocar un píxel ni descodificar una imatge. |
| `src/system/epub_book.{h,cpp}` | 155 + 486 | **El llibre obert**: un capítol inflat a la memòria gran (sostre 1 MB), una imatge en cau (sostre 2 MB), la resolució de l'`href` relatiu al capítol, i el recompte de grisos de la pàgina composta (`levels`). |
| `src/system/lua_api.cpp` (EPUB/ZIP) | ~300 | La **porta de Lua**: `epub.open`, `book:chapter/page/measure/close`, `zip.entries/open/extract`, i l'objecte d'una entrada (`size/name/read/close`). |
| `test/native/tests_zip.cpp` | 442 | El ZIP amb un fitxer de joguina fet a mà i blocs que ha comprimit el zlib de debò. |
| `test/native/tests_epub.cpp` + `_styles.cpp` | 718 + 184 | La maquetació, els blocs, les taules, les imatges flotades i els estils. |
| `data/app/EPUB/pos_launch.lua` | **3 959** | L'app: el prestatge, el llibre, els menús, el peu, la llista de lectures. |
| `data/app/EPUB/EPUB.md` + `PENDENT.md` | 494 + 258 | El disseny i els catorze forats coneguts del lector. |

## 3 · La llista de funcionalitats

Cada fila és **una cosa que es pot fer i provar tota sola**. «Avui aquí» diu què hi ha al lunokOS
**verificat al codi**, no al full de ruta.

### A · El motor (C++, dins del sistema)

| # | Funcionalitat | Al paper | Avui aquí | Què cal |
|---|---|---|---|---|
| **A1** | **El contenidor ZIP** — **fet** (i la fila va anar sense reapuntar fins al 8/11): llegir el final del fitxer, el directori central i les capçaleres locals; una entrada `stored` i una de `deflate`; buscar per nom; treure una entrada a un bloc del qui crida; refusar ZIP64, xifrat, mètodes estranys, noms llargs i bombes, **cada un amb la seva paraula** | `zip_archive.cpp` 508 + `storage_zip_source.h` 84 | **Hi és**: `lib/zip` —`Source`/`Entry`/`Archive`, **293 + 109 línies** i **7 casos** a `test/test_zip`— sobre un `zip::Source` que el nucli fa sobre `hal::IStorage` | Fet, i **com diu el seu contracte**: el deflate és `lib/inflate` (`stored` no descomprimeix res), **res no al·loca** (la taula d'entrades i el bloc del capítol són del qui crida, i l'única memòria pròpia és la finestra del registre final, estàtica i no de pila), i el que es refusa té el seu codi: `kNotAZip`, `kSplit`, `kZip64`, `kDirectory`, `kNoRoom`, `kBadData`, `kEncrypted`, `kMethod` i `kCrc` |
| **A2** | **El tokenitzador XHTML** — **fet el 7/11 (0.128.0)**: `lib/epub` (**186 + 805 línies**) i **12 casos** a `test/test_epub` | `epub_html.cpp` 773 | **No hi havia res**: aquí només hi ha `lib/json`, i cap lector d'XML ni d'HTML | Fet: paraules amb el byte, blocs, entitats, `script`/`style`/`head`/comentaris sencers fora, `br`/`hr`, imatges amb costat, `b`/`i`/`sup`/`sub` amb comptador, `<pre>` i els quatre marcadors de taula. **La sortida és d'un byte per codi** (Latin-1), que és el que la cara del llibre i `ttf::glyph_of` volen |
| **A3** | **El paginador** — **fet el 7/11 (0.130.0)**: `lib/epub` part 2 (`page.h` **138 línies**, `page.cpp` **646**) i **12 casos** a `test/test_layout` | `epub_layout.cpp` 836 | **No hi era**. El canvas i les mètriques sí que hi són: `ui::canvas_text`, `font_text_width`, `font_line_height` | Fet, i **reescrit**: aquí no hi ha `IFont`/`ICanvas` amb glifs i bitmaps. Una pàgina surt com un **pla** (paraules amb el seu lloc, regles i caixes de foto) i el nucli la pinta |
| **A4** | **Els senyals dins d'una línia** — **fet el 7/11 (0.129.0)**: `font::Ink` (negreta, cursiva i salt) a `lib/kernel/src/font.cpp`, `ui::canvas_text_styled` a `lib/kernel/src/ui.cpp` | `epub_layout.cpp` (`drawGlyph`, `drawRun`) | **No hi era**: `canvas_text` pintava una cadena sencera amb una cara i prou | Fet: la **negreta és un píxel més a la dreta** (el glif pintat dues vegades, que és el que fa una cara d'un sol pes), la **cursiva és un biaix fila a fila** (un cinquè de l'altura del glif, de la fila de baix a la de dalt) i el **`sup`/`sub` és un terç de línia amunt i un cinquè avall**, sense fer créixer la línia |
| **A5** | **El llibre obert** — **fet el 7/11 (0.131.0 i 0.133.0)**, foto inclosa: `kernel/book.h` (**88 línies**) i `lib/kernel/src/book.cpp` (**390**), 4 casos a `test/test_book` | `epub_book.cpp` 486 | **No hi era** | Fet: `open` amb l'adaptador sobre `hal::IStorage`, la taula d'entrades a la memòria extra (**128** com a sostre), `chapter(name)`/`chapter_at(i)` que inflen un capítol fins a **512 KB** al mateix bloc, `first_chapter()` (el nom que sembla un capítol, C2) i `page(from, w, h, style, fonts)` amb les mètriques de les tres cares. I des de la **0.133.0** les **fotos**: el `href` es resol contra el capítol (`img/x.png`, `../img/x.png`), `img::read_info` diu la mida, `img::decode` omple un bloc de la pàgina amb `img::scratch_bytes` sobre el bloc del flux comprimit, i **una sola foto en cau**. `ui::canvas_bitmap` la copia al canvas (D4) |
| **A6** | **El recompte de grisos d'una pàgina composta** (`levels`): es passeja pels píxels i compta quants nivells hi ha, que és el que decideix si la pàgina es pot girar amb `du` o necessita una passada que esborri | `levelsOf()` a `epub_book.cpp` | El concepte hi és (`hal::UpdateMode`, docs/50) però **cap app no pot preguntar-ho d'una pàgina** | Sortirà sol si la pàgina es compon dins d'un canvas de l'app: el nucli ja sap comptar els nivells (`ui::levels_shown`) |

**La taula del zip és de la mida del llibre i no d'un número fix** (8/11, 0.151.15): `zip::Archive::entries_in` llegeix el
registre que tanca el zip i en diu quantes entrades té, i el nucli demana exactament aquesta taula. Abans eren **128
fixes** i un òmnibus de cent obres dins d'un sol `.epub` (`100-mejores-obras.epub`, 231 MB) es va refusar mentre els llibres
de quaranta fitxers pagaven els mateixos 128. Amb el comptatge previ, un llibre de 8 entrades demana **1,2 KB** i
l'òmnibus de **648** en demana **98 KB**, i el sostre (`zip::kMaxEntries`, 4 096) només diu fins on està disposat a
caminar aquest lector. Mesurat a la placa el 8/11: els dos obren, `epub.entries()` diu 8 i 648.

**I el prestatge ja no deixa llibres fora en silenci** (8/11, 0.151.16): eren **24 llibres de 63 caràcters** de camí
—`char names[24][64]`, mil cinc-cents bytes a la BSS— i ara són **64 llibres de 200 caràcters**, en un bloc de **12 800 B
de la memòria extra** que es demana **el primer cop** que algú obre el prestatge i es queda tota la sessió (els camins que
s'han donat a una app han de viure més que la crida que els va fer). Amb 200 bytes hi caben `/littlefs/epub/` (quinze) i
un nom de cent vuitanta-cinc, més del que accepta cap dels dos sistemes de fitxers. A la placa: `epub.books()` dona els
**7** camins sencers i `mem` diu `extra memory 3053 of 4095 KB usable` amb el bloc ja pres.
| **A7** | **La disciplina de límits i de pila**: sostres declarats (capítol 1 MB, imatge 2 MB, nom 127 B), deflate en un bloc del qui crida (no 32 KB de finestra pròpia), taules del descompressor fora de la pila (el `loopTask` fa 8 KB i el paper va reiniciar la placa dues vegades per això) | tot el `core/` | Aquí el `lib/inflate` ja treballa sobre un bloc del qui crida i sense al·locar | Es manté la regla: **cap funció del motor al·loca**, i els blocs grans van a `extra_memory` |

### A2 · El que diu el tokenitzador, i les tres taules que són una decisió

`epub::Tokens` camina el capítol des del byte que li donen i torna un `epub::Token` per crida: **una
paraula** (amb el `block` que l'obre —només la primera del bloc, que és qui paga l'aire i la cara— i el
byte `at`), **una imatge** (amb l'`href` dins del zip, `at`, `after` i el costat on flota, llegit de
`style`, `align` o `class`), **un salt** (`<br>` o `<hr>`) o **una marca de taula** (obre cel·la, tanca
cel·la, tanca fila, tanca taula, en una cua de quatre: `</td><td>` són dues marques seguides i amb un
sol senyal se'n perdria una de cada fila).

Tres taules del fitxer són una **decisió** i no una traducció del paper:

1. **Les entitats**: les cinc de l'XML, les **60 de Latin-1** (`&eacute;` és `0xE9`, i això va ser un
dia una pàgina amb `caf&eacute;` al vidre) i les de la puntuació. Un nom que no és real queda **tal com
es va escriure**, que és el que vol veure qui llegeix un llibre vell.
2. **Els substituts de la puntuació**: la cara del llibre és Latin-1 i la canonada és d'un byte per
caràcter, o sigui que el guió llarg és `-`, les cometes `“ ”` són `"`, els punts suspensius són `.`, el
bullet és el punt volat `·`, el guionet bla (`&shy;`) no pinta res i l'espai dur és un espai. Una
ratlla llarga pintada com a `?` seria pitjor que una de curta.
3. **El rang C1 és Windows-1252 i no Latin-1**: `&#146;` és un apòstrof i `&#150;` un guió, que és el
que vol dir en un llibre dels noranta; els cinc bytes que cp1252 no fa servir són `?`.

I el que **no** fa, dit aquí perquè ningú el busqui: no llegeix el CSS del llibre, no fa columnes ni
dreta-a-esquerra, i **un byte que no és UTF-8 es tracta com a Latin-1** (n'hi ha de llibres etiquetats
d'una manera i escrits d'una altra, i un `é` sol no ha de ser un `?`).

### A3 · Una pàgina és un pla i no un dibuix (7/11, 0.130.0)

El paper componia la pàgina **pintant** dins d'un canvas mentre la maquetava, perquè el seu canvas era d'un
bit i un glif era un bitmap que hi enganxava. Aquí el text es pinta amb `font::runs` i `ttf`, que són del
nucli i saben de cares, escales i tinta, o sigui que el paginador calcula **on** i el nucli fa **què**:
`epub::layout()` omple un `Sheet` (una llista d'`Item` i un **dipòsit de paraules**) i en diu el resultat.

D'això en surten tres coses, i les tres són el motiu:

- **mesurar una pàgina no costa res**: és la mateixa llista i ningú no la camina (B4);
- **una pàgina es pot provar sense pantalla**: amb un regle de cara que diu que tota lletra fa sis píxels i
  tota línia deu, l'aritmètica d'una línia i la d'una taula es proven amb llapis (`test/test_layout`, 12 casos);
- i **la memòria és del qui crida**, com a tot el sistema: la llista i les paraules, perquè una paraula d'un
  capítol és un tros d'un buffer que no acaba en zero (A7).

Un `Item` és una **paraula** (`x`, `y`, cara, escala i tinta), una **regla** (l'`<hr>` o el subratllat d'una
capçalera) o la **caixa d'una foto** amb l'`href` al dipòsit. El que el paginador fa amb ells és el del paper
i amb les seves xifres: la línia es trenca on la paraula no hi cap, l'aire d'un bloc és una fracció de la
línia del cos (títol 2/3, `li` 1/4, `dt` 1/2, `dd` 1/6), la foto flotada té una banda del 45 % de l'amplada,
una foto que no hi cap **obre pàgina**, i una taula compta les columnes amb una sonda abans de col·locar la
primera cel·la.

**I una pàgina que comença al mig d'un paràgraf comença com el cos del llibre** (0.200.17): el tokenitzador es fa
al byte on arrenca la pàgina, o sigui que el `<p>` que obria les paraules queda enrere i el primer mot no porta
bloc. El full no pot quedar-se sense cara ni sense pas per això —un pas de zero és una línia de zero píxels, totes
les línies del full pintades sobre la primera, i una caixa que no s'omple mai—, i el que fa és començar amb el cos
del llibre, que és el que es veu del segon full d'un capítol ençà. I **el `<hr>` d'una pàgina que s'acaba allà no es
perd**: `Token::at` d'un salt és el byte del seu `<` i no el de després del tag, o sigui que la pàgina següent el
torna a trobar (`test_layout`, dos casos).

I **una cosa que el paper no sabia fer**: la sagnia d'una cita. Allà sortia del bloc que obria la paraula, i
dins d'una cita el bloc és `p` com qualsevol altre, o sigui que `<blockquote><p>…</p></blockquote>` —com
escriuen els llibres— no sagnava mai. Aquí el tokenitzador **compta** les cites, les figures i les
definicions i el `Token` porta `inset` (0.130.0).

### B · La porta de Lua

| # | Funcionalitat | Al paper | Avui aquí | Què cal |
|---|---|---|---|---|
| **B1** | `epub.open(unit, path)` → objecte llibre, amb el motiu quan no és un llibre — **fet el 7/11 (0.132.0)**, i **com a mòdul i no com a objecte**: hi ha **un sol llibre obert** al sistema (el capítol és mig megabyte de memòria extra) | `lEpubOpen` | **No hi era** | `epub.open(path)`, `close()`, `entries()`, `name(i)`, `first_chapter()` (docs/30) |
| **B2** | `book:chapter(href)` → bytes del capítol, i `close()` — **fet el 7/11 (0.132.0)**: `epub.chapter(name)` infla el capítol i en diu **quants bytes** (l'app no l'ha de tenir a la mà per llegir-lo) | `lEpubChapter` | **No hi era** | el mateix |
| **B3** | `book:page(from, w, h, opts)` → la pàgina composta — **fet el 7/11 (0.132.0)**: `epub.page(canvas, from, opts)` **pinta dins del canvas de l'app** i torna `next, ended, used, has_picture` | `lEpubPage` | **No hi era** | Resolt amb la decisió **D2**: cap superfície nova |
| **B4** | `book:measure(from, w, h, opts)` → on acaba la pàgina, sense pintar — **fet el 7/11 (0.134.0)**: `epub.page(canvas, from, {measure = true})`, que maqueta i no pinta (és com l'app va enrere) | `lEpubMeasure` | **No hi era** | el mateix, sense canvas |
| **B5** | Les opcions d'una pàgina: `face`, `title_face`, `small_face`, `dark` | `epubStyleFrom` | Les cares es donen per **número** (`ui.load_font`) i no per nom | `{face = <número>, title_face = …, dark = true}`, i `paper`/`ink` segons `dark` |
| **B6** | `zip.entries(unit, path)` → la llista d'entrades | `lZipEntries` | **No hi és** | surt de l'A1; l'app en llegeix el `container.xml` i l'OPF |
| **B7** | `zip.open(unit, path, name)` → entrada amb `size()/name()/read(from,len)/close()` | `lZipOpen` + l'objecte | **No hi és, i s'hi farà** (decisió de l'amo, 8/11): el lector no la demana —`epub.read` ja porta el `container.xml` i l'OPF— però **una altra app sí**, i l'exemple que va donar és un **navegador d'arxius**: obrir un `.zip` i ensenyar-ne el contingut no és una funció del lector. Surt de `zip::Archive`, que hi és sencer | `lZipOpen` + l'objecte sobre les mateixes `Entry` |
| **B8** | `zip.extract(unit, path, name, destUnit, dest)` → una entrada a un fitxer | `lZipExtract` | **No hi és, i s'hi farà** (8/11, pel mateix motiu que B7): treure un fitxer d'un zip a un disc és el que fa un navegador d'arxius a «descomprimir»; el lector no la necessita perquè `img::decode` llegeix **de memòria** | `extract` ja hi és a `zip::Archive`; falta la porta i el bloc de pas |
| **B9** | `surface:save(path)` (la miniatura `.ics`) | `ImageSurface::save` | **No hi és** (`ui.image_save` no existeix) | **Resolt el 8/11 (0.146.0) pel camí curt**: el cau el fa el sistema (`epub.thumbnail`, C11) amb un format de `lib/img` i **no cal desar cap superfície** |
| **B10** | `opens: "epub"` i `app.args.path`, i **el llibre obert recordat en un bloc `status`** (0.200.45): una arrencada sense fitxer obre el que estava obert —a la pàgina on era— i el prestatge és el que hi ha quan no n'hi ha cap | `paperos.opened_file` | **Sí** (0.120.0) | res |

### C · L'app (Lua)

| # | Funcionalitat | Al paper | Què cal aquí |
|---|---|---|---|
| **C1** | **El prestatge** — **fet el 7/11 (0.134.0)**: `epub.books()` al sistema (les `.epub` de `/epub` del flaix i de la targeta) i una `ui.icon_grid` a l'app. **I el peu des del 8/11 (0.147.0)**: la **banda de 84 files** d'una pàgina —el paper, la línia a dalt i una fila de paraules— amb **els llibres que té a l'esquerra** i **el que fa el centre a la dreta**, i la graella amb 8 files d'aire a sobre; la **tira de boles del prestatge del paper no hi és a posta**: la graella ja diu en quina pàgina és (`2 / 3`) al peu de la seva caixa i el sistema va decidir que el peu d'una graella substitueix la tira de boles, i dos comptadors del mateix número en un vidre són un de massa | `shelf*` de l'app | **L'app no pot llistar el flaix** (està en capsa), i el prestatge és del sistema: la porta `epub` en diu els camins |
| **C2** | **Obrir un llibre** — **fet el 8/11 (0.142.0)**: `META-INF/container.xml` → OPF → **`dc:title`** i **`manifest`/`spine`**, llegits a l'app amb `epub.read` (B6); els `href` es resolen contra la carpeta de l'OPF (`../img/x.png` → `img/x.png`) i **un fitxer del `spine` que el llibre no porta es descarta**; si l'OPF no es llegeix o no diu cap capítol que hi sigui, les entrades `.xhtml`/`.html`/`.htm` fora de `META-INF/` per ordre de nom, que és el que el lector feia | `openBook()` | **Fet**: `book::read` (bloc propi de 64 KB, la porta copia a Lua) i el lector de l'OPF a l'app; el títol va a la barra i el comptador del peu (`Chapter i/n`) compta el `spine` |
| **C3** | **Passar pàgina** — **fet el 7/11 (0.135.0)**: **sense cap botó**, com demana l'amo. El dit: `drag` a l'esquerra = pàgina següent, a la dreta = anterior, cap amunt = **principi del capítol** (`touch.gesture`, 60 px). Les tecles: la 1 enrere i la 0 i la 2 endavant, que és el mateix ordre que els dits. ~~I des del 0.140.0 el toc~~: **el toc no gira res des del 0.200.21** (l'amo: *«el toc a esquerra o dreta per passar pàgina es un error... treu-lo, si no, es impossible entrar a pantalla completa o sortir-ne amb els 3 tocs»*). Una pàgina que gira amb un toc gira mentre algú toca per una altra cosa, i **els tres tocs que tanquen l'app són tocs també**: el que gira és la fregada (i les tecles, quan la pàgina està entrada), i un toc només té una feina —al peu, que obre el menú—. **I des de la 0.200.24 els tres tocs no tanquen el lector** (l'amo: *«desactiva els 3 tocs per tancar l'app de reader epub»*): la pàgina els demana amb `touch.triple_tap_close(false)` i en fa el que el sistema en feia menys l'últim pas —treure el menú o l'índex que hi hagi a sobre i tornar la barra quan el llibre té la pantalla sencera—, o sigui que el llibre es queda obert i les portes de sortida són la pinça, els tres tocs de la tecla del mig i el menú del sistema **I des del 0.141.0 les tecles són de la pàgina només quan el centre la «entra»** (la porta del `ui.slider`, demanada per l'amo): abans, les fletxes són el recorregut del dial —i en aquesta pàgina no hi ha cap control a recórrer—; el centre entra i surt, el peu diu `keys` mentre dura, i un menú o un avís se'n porten el dial i el mode | `nextPage/prevPage`, `on_tap` | Endavant és el byte que va dir la pàgina; **enrere** és caminar el capítol amb `measure` (B4). La pàgina **no té cap control enfocable**, i per això el dial és de l'app i arriba a `on_button` (docs/30) |
| **C4** | **Els menús** `Book` (Shelf, Contents) i `View` (Full screen, Dark page / Light page) — **fet el 7/11 (0.137.0)**: **i des del 0.200.20 també s'obren amb un toc al peu**, que és l'única franja de la pàgina que no fa res amb un dit i que diu `menu` quan no ha de dir cap altra cosa: la pitjada llarga d'un segon sense moure's més de vint píxels —i que només arriba quan el dit s'aixeca— era una porta que només trobava qui ja la sabia (l'amo: *«Continuo sense veure el menú contextual… ON ES?»*).  `ui.menu_bar` **només mentre el menú és obert** (un control fix es queda el dial i les tecles deixen de passar pàgina), obert amb un **toc llarg** i tancat amb un altre toc llarg, un toc fora de la fila o un swipe; el `Book` porta el Shelf i el `View` les dues casetes, que són l'estat de la pàgina. Les **Contents** hi són des de la 0.143.0 (C14). **I el títol que baixa és el de la persona** (0.200.40): el `Book` de primer —que és on són el Shelf, les Contents i la Page— i després el que va triar l'última vegada, perquè un lector que canvia la pàgina fosca o la pantalla sencera dues vegades seguides no ha de desplegar el `View` a mà cada cop; des de les tecles demana el `Book` (0.145.0) | `paperos.ui.menubar` | `ui.menu_bar` hi és |
| **C5** | **El peu** — **fet el 7/11 (0.138.0, i refet igual que el del paper el 0.138.1)**: **les 84 files del lector del paper** —una línia a dalt, `Chapter i/n - p%` a l'esquerra amb el final del capítol a la dreta, i **sota la tira de boles**—; `i/n` són els capítols que es veuen (`.xhtml`, `.html` i `.htm` fora de `META-INF`) i `p%` és del **llibre**; les pàgines del capítol es caminen amb `measure` **de fons, quatre per torn**, i la taula del byte on comença cada pàgina dona el nombre, la pàgina on ets i **el gir enrere sense caminar**; la tira és **el paginador del sistema**, un `ui.dots` (0.176.0): les boles de 25 i 19, el pal de 3, l'aire de 7 i les tres marques de 16, 12 i 8, exactament el que porten el peu d'una llista i el d'una graella. El `·` del paper és un guió perquè la cara del sistema és ASCII (D3) | `foot*`, `strip` | **Fet a l'app fins a la 0.175.0 i del sistema des de la 0.176.0**: l'app dibuixava la seva tira de boles de 12 píxels amb 6 d'aire i una finestra de 14, i era **el segon paginador** d'aquest arbre —una altra mida i un altre dibuix per al mateix control, que és el que l'amo no volia—. Ara és un `ui.dots` amb `pages`, `current`, `level` i `background`, i la finestra de catorze boles la fa el control |
| **C6** | **La llista de lectures** — **fet el 7/11 (0.134.0)**: una línia per llibre `camí TAB capítol TAB byte`, a **la carpeta de dades de l'app** (una app no escriu al costat del llibre) | `readingList*` | `fs.read`/`fs.write` sobre `fs.data()` |
| **C7** | **La portada com a estat** — **feta el 8/11 (0.144.0)**: la portada és **una foto del llibre** (l'ítem que el bany de dades de l'OPF anomena: `<meta name="cover">`, `properties="cover-image"` o un id/nom amb `cover`), es dibuixa **centrada** amb `epub.picture` i **conserva el seu paper** (no s'inverteix a la pàgina fosca); **seu abans de la primera pàgina del primer capítol i només allí**, s'hi arriba amb enrere (la fregada a la dreta o la tecla 1, que és el que hi ha des del 0.200.21) i se'n surt endavant. Com que la primera pàgina comença al byte zero, el «sóc a la portada» **es desa amb la posició** (quart camp de `reading.txt`) i el llibre s'obre on es va deixar. El peu diu `Cover - right to read` i la tira de boles no hi és | `book.cover` | Fet: `book::picture_into` + `epub.picture` al sistema i l'estat a l'app |
| **C8** | **La pantalla de càrrega** — **feta el 8/11 (0.140.0)**: «Opening the book...» i el nom del llibre en un canvas de la mida de la pàgina, presentat **en aquest torn**, i el llibre s'obre **al torn següent** (el panell només viatja quan el callback s'ha acabat); el camí que obre el llibre és el mateix tant si ve del prestatge com de `run` | `openOnNextTurn` | Res de sistema: el bucle de l'app (`pending` i la primera línia del torn) |
| **C9** | **El paper fosc i el clar** — **fet el 7/11 (0.137.0)**: `epub.page(..., {dark = true})` (la tinta passa a 15 i les planxes s'inverteixen en copiar-les) i l'app que neteja el canvas a 0 i posa el peu en blanc; **només per a la pàgina del llibre**, ni el prestatge ni la portada, i **no es desa**, i la casella del menú `View` la gira | `dark` | Fet a `book.cpp` (`page_into`), `ui::canvas_bitmap` i l'app; dues proves a `test_ui`
| **C10** | **La passada de la pàgina** — **feta el 8/11 (0.140.0)** i **esmenada el 3/12 (0.200.39)**: `gl16` quan la pàgina que marxa i la que arriba són **de dos tons** —un `du` deixava la pàgina de sota a un terç de la seva tinta i les paraules del full que marxava es veien sobre el que arribava (l'amo: *«no puc canviar de pàgina enlloc perquè fa coses rares»*), i `gl16` neteja els setze nivells amb un sol parpelleig i els mateixos 450 ms—, i la passada que esborra (`gc16`) quan no. Aquí no cal comptar els nivells d'una pàgina: el motor pinta **paraules, regles i planxes** i res més, o sigui que una pàgina sense planxa és tinta i paper i `epub.page` ja ho diu amb `has_picture`; la flag del lector és la de la pàgina que hi ha al vidre i el gir decideix amb les dues | `turnPage()` | Fet a l'app: `present_page` (`ui.present('gl16')` / `ui.present('gc16')`) |
| **C11** | **El cau de miniatures** — **fet el 8/11 (0.146.0)**: la portada escalada a 64 píxels i escrita **al costat del llibre, amagada i amb el nom del fitxer a dins**: `.<fitxer del llibre>.cache.ics` —amb el `.epub` inclòs, o sigui `/epub/.la-vaca-cega.epub.cache.ics`—, un `ICS1` de quatre bits per píxel, o sigui **la mateixa mena de fitxer que una foto** i no un truc del lector: el cau que escriu una app és una imatge per a la següent. **L'escriu el sistema** (`book::thumbnail`) perquè una app no escriu al costat del llibre (C6), i la demana amb `epub.thumbnail(name[, max])` un cop per llibre obert i **dins d'un `pcall`**. Les altres dues regles del paper es guarden: **un cau que ja hi és i és sencer no s'escriu** (és una escriptura al flaix i el llibre no ha canviat; el que la mesura diu és si el fitxer fa el que diuen les dues paraules de la seva capçalera, i un que es va quedar a mitges per una corrent que se'n va anar es torna a escriure, i una escriptura que falla **esborra** el que ha deixat) i **l'espai es pregunta abans d'escalar** (per sota de 8 KB lliures no s'escriu). **I l'escalat és la mitjana de la caixa i no la cantonada** (0.200.41): mostrejar l'angle es menjava el marc i les ratlles primes d'una caràtula de dibuix —una portada de tres-cents píxels en setanta-dos deixava el dibuix en una marca petita al vidre—, i **una amplada senar s'escriu una columna més ampla**, perquè el lector del cau refusa un header senar i la portada de `The Time Machine` no es podia llegir | `saveThumb()` | Fet: el format a `lib/img` (`ics_bytes`/`ics_header`/`ics_row`, i `ICS1` llegit per `img::decode`), el camí i les tres regles a `book::thumbnail`, la porta a `epub.thumbnail`; **no cal B9**. **I des de la 0.192.38 el mateix cau el fa el sistema per a qualsevol foto** (`kernel::thumb` darrere de `fs.thumbnail`): la portada d'un llibre i la cara d'una foto són el mateix fitxer, al mateix lloc, amb les mateixes tres regles, i l'app només diu quin fitxer dibuixa (docs/30, docs/45) |
| **C12** | **Un error és un avís** — **fet el 8/11 (0.140.0)**: el llibre que no s'obre, el capítol que no té paraules que aquest lector sàpiga llegir i la pàgina que no es compon són una **banda d'avisos** (`ui.notification_bar`) sobre el prestatge o sobre la pàgina, i la targeta de l'avís obre una **targeta** (`ui.dialog`) amb la frase sencera; el registre continua dient-ho per a qui llegeixi la consola | `oops()/showError()` | Fet a l'app (`put_a_notice` i `show_error`); `ui.notification_bar` + `ui.dialog` hi eren |
| **C13** | **Dues cares del llibre** — **feta el 8/11 (0.140.0)**: `/fonts/dejavuserif-latin1.ttf` pel cos i `/fonts/dejavusans-latin1.ttf` pels títols, les dues del disc i les dues amb les lletres de Latin-1 (**21 360 B, 232 glifs, 77 punts i 5 contorns al més gran**, feta amb `tools/ttf_latin1.py` des del DejaVu Sans), i la cara del sistema si no hi són; `epub.page` ja prenia `title_face` | `bookFace` | Fet a l'app; el motor no canvia |
| **C14** | **L'índex del llibre** — **fet el 8/11 (0.143.0)**: el `nav` d'EPUB 3 o el `toc.ncx` d'EPUB 2 —una etiqueta i un `href`, amb el `#fragment` fora, i l'`href` convertit en un capítol del `spine`—; dues entrades al mateix fitxer deixen només la primera, i un llibre que no en declara cap **se'l fa** (`Chapter k`) si té més d'un capítol. La pantalla: `Book → Contents`, una `ui.list` que es pagina i **files que són controls** (el dial les camina i el centre n'obre una), la fila del capítol obert marcada, la llista oberta a la seva pàgina, i **el swipe passa la pàgina de la llista** —des del 0.200.43 el lector no toca cap gest mentre la llista és al vidre: abans tancava l'índex a cada fregada, o sigui que passar full a la llista era tornar a la pàgina del llibre (l'amo: *«Al canviar de vista, els gestos s'han de treure i posar els propis»*)—, i les portes de sortida són els tres tocs i un toc llarg, **i des de la 1.1.50 la tecla `back` del sistema a la capçalera de la pàgina** (docs/93 §5: una porta que no es veu no és una porta) | **No hi és al paper** (`PENDENT.md` pas 1) | Fet a l'app amb `epub.read`; el motor no canvia |
| **C15** | **Anar a una pàgina pel número** — **fet el 8/11 (0.145.0)**: `Book → Page` obre **la llista de les pàgines del capítol** (una fila `Page k` per cada pàgina que el comptatge del C5 coneix), oberta a la pàgina que hi ha al vidre i amb aquella fila marcada; el dial les camina, el centre o el dit n'obren una, i el lector salta al **byte on comença** aquella pàgina amb un Rentat (un salt de deu pàgines no és un gir). **El número es camina i no s'escriu**: un camp que pren un número porta la banda del teclat, 581 files d'aquest vidre, i és més lent que una llista (docs/30). I des de la 0.145.0 **el menú s'obre des de les tecles** (un toc llarg del centre, amb el `Book` desplegat) perquè el dial el pugui recórrer | **No hi és al paper** (pas 14) | Fet a l'app; el motor no canvia |
| **C17** | **Les anotacions** — **fet el 11/12 (1.1.48)**: **una pitjada llarga sobre el text obre un tros i la segona el tanca** —no una fregada, que ja és passar pàgina—, i aleshores surt la targeta de les tres portes del lector del paper: **`Highlight`**, **`Note`** —el tros amb una caixa de text i la banda del teclat— o **`Cancel`**. `Book → Marks` llista el que el llibre té marcat, i la fila triada es pot tornar a obrir (`Go to it`) o treure (`Delete it`). **Una anotació és un tros de bytes i no una caixa de píxels** (`from..to` del capítol), o sigui que sobreviu a un canvi de mida de la lletra i a un altre aparell, i el fitxer és de l'app —`/data/reader/notes/<camí>`— perquè un llibre pot ser de només llegir (docs/70). El dibuix és `epub.mark`: dos píxels sota **cada paraula** del tros, amb els seus forats, i el peu diu `hold the end` mentre es tria | El lector del paper té subratllats, notes i marcadors des de sempre, i són el que fa que un llibre sigui d'estudi | **Res del sistema**: els ítems de la pàgina ja porten el seu byte i la seva caixa (A3), `epub.mark` i `epub.text_of` són del nucli, i el mòdul de l'app és `apps/reader/marks.lua` —la pàgina, la targeta i la llista— amb `apps/reader/notes.lua` pel format del fitxer. `reader.lua` va arribar al sostre de 98 304 B d'un fitxer d'app (D6) i el que s'ha partit és el que es pot dir en una frase |
| **C18** | **El peu configurable** — **fet el 11/12 (1.1.48)**: les paraules del peu de KOReader que aquest sistema pot dir —`page`, `chapter`, `progress`, `book`, `time`— triades amb una llista del sistema amb la seva casella, en l'ordre de la taula i no en el que es van triar, i desades a `/data/reader/foot.txt` perquè són de l'app i no del llibre. Un mot que no té res a dir aquell moment no surt, i el peu respon a l'instant perquè es demana una frase a `look.foot_text` (docs/46, docs/70) | El lector del paper té un peu configurable i és la pantalla que es mira sempre | **Res del sistema**: `ui.list`, `ui.list_entry` i un fitxer de l'app. El mòdul és `apps/reader/look.lua` |
| **C19** | **El comptador de refresc** — **fet el 11/12 (1.1.48)**: una passada sencera del vidre (`gc16`) cada deu fulls girats, encara que la pàgina sigui de dos tons, que és el que treu el fantasma d'un text després de vint pàgines de `gl16`. El comptador compta **fulls girats i no pintades**: una targeta que s'obre i es plega no és una pàgina que s'hagi llegit (docs/46, docs/50) | KOReader ho fa cada N pàgines i és el que va demanar l'amo | Res: és un número i una decisió del mode dins de `present_page` |
| **C20** | **El solapament de la pàgina** — **fet el 11/12 (1.1.48)**: la pàgina nova comença **dues línies abans** del final de la que es llegeix, o sigui que el fil d'un paràgraf no es perd perquè hagi girat el full. El motor és qui ho diu: `epub.page(..., overlap = n)` torna un **cinquè número**, el byte de la primera paraula de les últimes `n` línies (`-1` quan no se n'ha demanat cap), i el lector només el pren si mou la pàgina de debò —més enllà de `from` i abans de `next`— (docs/46, docs/70) | És el `page_overlap` de KOReader | `epub::Style::overlap` i `epub::Result::overlap` al paginador: les línies es reconeixen pel `y` dels ítems, o sigui que no cal cap còpia del text |
| **C21** | **Els ajustos d'un llibre** — **fet el 11/12 (1.1.48)**: el **marge** i els **dos passos de la lletra** (el cos i els títols) d'un llibre, amb tres tries cada un, a `/data/reader/books/<camí>` —la mateixa clau que les anotacions— i els de tots a `/data/reader/layout.txt`, que és el que llegeix un llibre que no té el seu. `For every book` copia els tres números als de tots i `This book only` esborra el fitxer del llibre. **I la pantalla no és una llista de títols** (1.1.50, l'amo: *«i la vista Layout ? perqué no son controls UI ¿?»*): els tres números són **`ui.selector`** —el nom a l'esquerra i el valor amb la fletxa a la dreta— que obren la targeta del sistema (`ui.picker`), i les dues destinacions són **`ui.button`**, amb una fila i una tecla de 84 px (9 mm). **I són el camp del sistema i no una variant**: el nom va en el to `dim` i més petit i la resposta en tinta, que és com el pinta `selector_draw` i com es veuen tots els camps de Settings (1.1.50, docs/90; abans hi posava `dim = 0` i es veien com un control a part). **I la targeta de triar tapa els controls sencers, no a mitges** (1.1.50, l'amo: *«perqué els desplegables es solapen?»*): anava a `(20, 160)` amb 300 px d'alt i la seua vora tallava el primer camp pel mig; ara comença on comença el primer camp i arriba al peu de la pàgina, amb la mateixa amplada, i va **dins del canvas de la pàgina com a últim fill** (a l'arrel el sistema la pintava i els fills de la pàgina li quedaven per davant). És el que fa la targeta dels ajustos del sistema. **I la targeta del número és el `ui.picker` del sistema i no un menú** (11/12, trobat al vidre): un `ui.menu` marca la fila on és el dial i només mentre el cercle és al vidre, o sigui que la targeta d'un marge ensenyava tres números i **no deia quin té el llibre**; el `picker` diu el nom del camp a dalt, marca el triat amb una banda de tinta sempre, i és el mateix control que fan servir els ajustos per a la seua hora. I el `ui.rect(..., 'gc16')` que hi havia per rentar el paper de sota ja no hi és: **les targetes netegen el seu paper elles mateixes** des de l'11/12 (docs/93 §4.1). És el `configurable.lua` de KOReader, que són seixanta-vuit línies (docs/46, docs/70) | KOReader té els ajustos per llibre amb els de tots a sota, i és el que fa que un llibre de poemes i un manual no es llegeixin igual | `epub.page` ja pren els passos i el marge és la caixa del canvas: **no cal res del sistema**. El mòdul és el mateix `look.lua` |
| **C22** | **Les notes al peu com un popup** — **pendent**: `readerlink` de KOReader obre la nota en una targeta i torna al lloc amb una pila de retorn. Aquí el motor ja té els noms (`epub.anchor`) i falta el token del **enllaç** (`<a href="#nota7">`) per saber que unes paraules són una porta (docs/46, C17) |
| **C23** | **Els tweaks de CSS per llibre** — **pendent, i és una decisió de l'amo**: KOReader té cent entrades `{id, title, css}` que crengine aplica al full d'estils del llibre; nosaltres no tenim motor de CSS (el tokenitzador llegeix el que necessita i prou) i el que es podria fer és una taula curta de **tres o quatre coses** —la sagnia, l'aire entre paràgrafs, els títols en versaletes, les imatges fora— aplicades al paginador (docs/46, A2)
| **C16** | **La miniatura a la cel·la del prestatge** — **pendent** (8/11, i és l'última cosa que li falta al prestatge): la cel·la d'un llibre ha d'ensenyar **la seva portada llegida del cau** —`.la-vaca-cega.epub.cache.ics`, que ja s'hi escriu des del 0.146.0 (C11)— i no el número `01` d'avui. És el que fa l'app **Files** amb la previsualització d'un fitxer: la icona d'un element és la imatge d'aquell element. **No cal res del sistema**: el cau **és una foto** (`ICS1`, i `ui.image` llegeix un fitxer), i una cel·la d'una `ui.icon_grid` pot ser un control de l'app des de la 0.105.0 (`cells_of_the_kernel = false`, `icon_grid_cell` diu on va) | El prestatge del paper no tenia cel·les: hi havia el nom i la unitat d'un llibre, i la miniatura era per a `Files` | El cau i la seva lectura com una foto ja hi són (C11 i `lib/img`), i el sistema en fa la cara de qualsevol fitxer (`fs.thumbnail`, 0.192.38); **queda la cel·la del prestatge del lector** i el que fa si el cau no hi és (la marca d'avui, `01`). El `Files` sí que dibuixa la cara d'una foto des de la 0.192.38 (docs/30, docs/45) | **I les portes del mòdul es connecten abans de la primera pàgina del prestatge** (1.1.50): `show_shelf` crida `cells.queue_the_covers` i una arrencada que ensenya el prestatge —una placa sense cap llibre començat— petava amb `cells.lua:43: attempt to index a nil value (upvalue 'ctx')`; a l'emulador no es veia perquè allà sempre hi havia un llibre recordat. 

**Una portada que no surt diu per què** (8/11, 0.151.20): `book::picture_why()` és la raó per la qual
`load_picture_named` ha refusat una foto, i n'hi ha set —no hi ha llibre obert, el llibre no porta cap
entrada amb aquell nom, l'entrada és una carpeta, **l'entrada fa N B i el bloc en fa 262 144**, el flux no
surt de la seva compressió, el fitxer no és una foto que aquest sistema llegeixi, NxM és més gran que una
pàgina del vidre, o no hi ha lloc per al fitxer o per als seus píxels—. Arriba a tres llocs: la línia
`[W][BOOK]`, el refús d'`epub.picture` (que el lector escriu a la consola amb el nom) i el d'`epub.thumbnail`.
Abans deia `the picture … cannot be read` i prou, que és mitja resposta; el cas que la va fer escriure és la
portada del `Don quijote`, que el nom ja el diu sencer (`OEBPS/Images/don quijote- cervantes.png`) i que per
tant havia de ser un dels números i no una endevinalla.

I ho era, tres vegades seguides: la portada fa **1 046 256 B** i el bloc era de **262 144** (0.152.1); després
va ser el raspall del flux, que era de mig megabyte i no creixia (0.152.2); i la tercera és la que queda
oberta i és del tot una altra cosa: les dades surten senceres i el que les refusa és el lector de capçaleres de
`lib/img` (`89504e47 0d0a1a0a` és una **PNG**, o sigui que el fitxer és bo). Amb el llibre obert i res més hi
ha **2 566 863 B** de PSRAM i la foto en vol uns **2,1 MB** —el fitxer i el flux—, o sigui que hi cap; dins de
l'app no hi cap encara, perquè el canvas, les dues cares i el llibre ja en tenen una part. Les dues feines que
queden són, doncs, **que `lib/img` digui quin tros de la PNG no entén** (i l'entengui) i **que una foto d'un
megabyte es descomprimeixi a trossos** en lloc de demanar un bloc de la seva mida.

**I el que ja no és una endevinalla**: `el bloc d'una cosa és la mida de la cosa` (0.152.1 i 0.152.2) —el
fitxer d'una foto, els seus píxels i el capítol obert— i el raspall d'un flux creix amb l'entrada, amb el bloc
nou abans que marxi el vell.

**La icona i l'splash, portats del paper amb la recepta que els va fer** (8/11, 0.151.17): l'app del
paper portava `icon.icn` (el format d'M5, 4 418 B) i `splash.png` (6 924 B, 420×520), i el que s'ha
portat és **el dibuix font** i **la recepta**, no els dos fitxers tal com eren:

| Fitxer aquí | Què és | Mida |
|---|---|---|
| `apps/reader/res/icon-source.png` | el dibuix que una persona edita: `OLD/PaperOS/tools/icons/EPUB.png`, escala de grisos | 448×448, **2 818 B** |
| `apps/reader/res/icon.png` | la icona que nomeja el manifest, feta amb `tools/make_icon.py` | 94×94, **1 760 B** |
| `apps/reader/res/splash.png` | la composició de `splashgen.py`: la icona a 232 px, una ratlla, `EPUB`, `loading...` i el peu | **223 × 451, 6 217 B** (420×520 i 6 876 B fins a la 0.179.39, que la retalla al dibuix) |

L'`icon.icn` **no s'ha portat**: aquest sistema no llegeix aquell format i el manifest apunta al PNG
(docs/40). La recepta viatja com a `tools/app_splash.py` —el `splashgen.py` del paper amb la capçalera
d'aquí— i es torna a fer amb una ordre; **l'única diferència amb l'original és el peu**, que deia
`PaperOS` i aquí diu `lunokOS` (`--foot PaperOS` el torna a fer igual).

I el sistema **ensenya el dibuix abans de carregar res** (0.151.17): l'arrencada es va partir en dues
meitats i la imatge va entre elles, perquè abans el `splash` sortia **després** de llegir el fitxer de
l'app —98 304 B de munt i una lectura— i de construir la màquina de Lua, i mentrestant el vidre no deia
res. El detall de l'ordre és a docs/40; la pàgina de l'app no canvia, i el lector no en sap res.

**El prestatge porta les caràtules, i el dit hi tria** (0.200.18, i amb això C16 deixa de ser un forat). Tres coses hi havia
darrere del mateix símptoma —«no veig les caràtules i no puc triar el llibre»—:

- **Una graella de cel·les del nucli no es podia tocar.** `ui.icon_grid` amb `items` pinta les cel·les ell mateix, o sigui que
  no hi ha cap control sota el dit: el contacte cau a la caixa de la graella i la branca que preguntava quina cel·la era
  (`icon_grid_hit`) era **codi mort**, perquè el contenidor torna abans que s'hi arribi (0.188.4). El dial sí que triava —les
  fletxes mouen el `index`— i el dit no. Ara el contacte pregunta la cel·la, hi posa el cercle i el rellevant crida `on_pick`,
  amb la mateixa parella de moments que té el dial, i hi ha un cas que ho prova (`test_apps`).
- **I el prestatge era exactament això**: una graella d'`items` amb el número i el títol. Ara les cel·les són de l'app
  (`ui.grid_entry` amb un canvas per caràtula i un label amb el títol), com les del llançador: el cau que `epub.thumbnail`
  escriu des de la 0.146.0 es pinta amb `canvas:image` —un `ICS1` és una foto d'aquest sistema— i un llibre que encara no en
  té se'l fa un per torn mentre el prestatge és al vidre (obrir, preguntar la portada a l'OPF, `epub.thumbnail`, tancar), o
  sigui que un prestatge de llibres que ningú no ha obert s'acaba omplint sol.
- **I un capítol s'acabava i no hi havia porta.** El peu deia `chapter end` des de la 0.138.0 i el dit endavant no feia res:
  un llibre llegit full a full s'aturava al final de cada capítol i l'única manera de seguir era obrir l'índex. Ara el full
  que s'acaba obre el capítol següent de l'spine, i el primer full d'un capítol enrere és l'últim del capítol de davant.
  I el text té **vint-i-quatre píxels de marge** a cada banda: el canvas de la pàgina era la vista sencera i les lletres
  tocaven la vora del vidre (el peu i la tira es queden amb tota l'amplada, que són la fila del sistema).

**I una finestra d'alarma no tanca el llibre** (0.200.45, l'amo: *«l'EPUB tanca el llibre actual quan salta una alarma»*).
Una alarma de fons —la mostra de la `battery` o la del `meteo`, cada deu minuts— **aparta la pàgina del davant** i la torna a
arrencar quan la finestra s'ha tancat (docs/60), i el que la persona ha de trobar és la pàgina on era. El camí del llibre viatja
amb l'apartada i hi ha **dues portes** que el tornen, i totes dues hi són a posta:

- **El nucli li dona el fitxer que tenia**: `deliver_alarms` desa `luabind::app_path()` amb l'apartada i el passa a la tornada
  com `AStart::path`, que és el que el `power::save_session` ja feia pel son profund. És la porta que val per a qualsevol app
  que s'obri amb un fitxer —l'`editor` amb el seu document—, i **els commutadors del manifest no viatgen en una tornada**:
  `opensArgs` és de la porta i no del fitxer, o l'`editor` tornaria de només lectura (docs/40).
- **I el lector ho recorda sol**: el llibre obert viu en un bloc `status` de 256 B (`remember_the_book`), que és la sessió que
  el nucli desa a la targeta —el `state` no val, perquè s'esborra a cada arrencada de debò i el nom del document no hi va
  (docs/30)—. **Qualsevol arrencada sense llibre obre el que estava obert, a la pàgina on era**, i el prestatge és el que hi ha
  quan no n'hi ha cap: la primera vegada, o després d'haver-hi anat, que és l'única porta que buida el bloc (B10). El llibre es
  busca a la llista que el sistema ja dona (`epub.books`) i no al disc: una app no camina el flaix (docs/70).

**On era dins del llibre no es desa dues vegades**: el capítol i el byte ja són al fitxer de posicions (C6), i el `status` només
diu quin llibre. La prova és `test_a_window_of_an_alarm_does_not_close_the_book`, i s'ha comprovat que passa amb **qualsevol de
les dues portes sola**.

**I el llibre torna sense que el vidre se n'assabenti** (0.200.54, l'amo: *«l'EPUB posa "Opening book" cada pocs minuts degut a
les apps cridades per alarmes … l'epub no hauria de mostrar res i l'usuari no notaria res»*). Tornar al llibre no n'hi havia prou:
la pàgina es **repintava sencera** —el rentat d'`ui::attach()` i la pàgina de càrrega de C8— cada cop que la `battery` deia
l'hora, i el que la persona veia era el llibre parpellejant cada deu minuts. Una finestra d'alarma no pinta el vidre, o sigui que
**el que hi ha és exactament la pàgina que es va apartar** i no hi ha res a posar-hi:

- **El nucli ho diu**: compta les passades de la pàgina abans i després de la finestra (`kernel::ui::page_paints()`), torna a
  enganxar la vista **sense rentat** quan el número no s'ha mogut i ho diu amb `app.args.quiet` (docs/30, docs/60). La franja no
  es toca: el nom del llibre hi era i hi és. **I el comptador no mana sol** (0.200.59): un vidre que s'havia adormit no té el
  dibuix de ningú —la finestra no l'ha tocat, però el que hi ha és l'última cosa pintada abans d'adormir-se i `run_app` el
  despertarà amb un `splash::hide()` que renta el panell sencer—, o sigui que la tornada es pinta com sempre i el registre no diu
  que el vidre encara sigui seu. Sense això el que quedava era un vidre en paper fins que la persona el tocava.
- **I el fitxer fa la meitat que li toca**: amb `quiet`, `open_book` **compon la pàgina sencera i no la presenta** —el buffer ha de
  dir la veritat, o el primer toc compondria un forat— i en acabat llença el dany amb `ui.forget_damage()`, que és el que fa que
  el `ui.present()` del bucle (cada 50 ms) no pagui cap passada. Se salta la pàgina de càrrega (`pending` directe, docs/46 C8) i
  el peu i la tira no tornen a dir el que ja diuen: el recompte del capítol comença de zero i hauria pintat un `0%` damunt del
  `21%` que hi ha al vidre. **El silenci s'acaba amb el primer gest o la primera tecla**, i aleshores el peu diu el número bo.
- **Si el prestatge és el que torna** (un llibre que no s'obre, o cap de recordat) passa el mateix: `show_shelf(why, silent)`
  construeix la graella perquè el dit hi tingui què prémer i **tampoc no la presenta** —i en acabat el dany es llença igual—, o
  sigui que una persona que fulleja el prestatge no el veu parpellejar cada deu minuts.

La prova de tot això és la mateixa `test_a_window_of_an_alarm_does_not_close_the_book`, que des de la 0.200.54 també comprova que
el comptador de passades **no es mou** en tota la finestra i la tornada.

### D · El que el sistema encara no té i l'EPUB demana

| # | Què | Per què l'EPUB el necessita | Mida |
|---|---|---|---|
| **D1** | **La pantalla sencera** — **feta el 7/11 (0.136.0)**: `ui.full_screen(true/false)` al sistema (la barra marxa, la vista passa a 540 × 960 des de la fila 0, i l'app rep `on_resize`); **els tres tocs són del sistema** i se'ls queda de la cua abans que l'app els llegeixi; i una app que s'acaba torna el vidre tota sola (per les bones o per un error) | El lector del paper té `paperos.fullscreen` i sense això perd 48 files i el gest de dos tocs | Fet: `make_view` a `lib/kernel/src/ui.cpp` (una sola funció fa la vista sencera i la de sota la barra), `bar::show`, `touch::take_gesture_of` i els quatre finals d'app de `shell.cpp` (el tancament, la mort entre torns, la mort al primer torn i la finestra d'una alarma) |
| **D2** | **Com torna la pàgina** — **decidit el 7/11 (0.132.0)**: **dins d'un canvas de l'app** (`epub.page(canvas, from, opts)`) | És la decisió de menys codi: aquí la vista ja és un canvas i no caldria `free()` ni un tipus nou | 0 tipus nous: `ui::canvas_book_page` camina el pla i el pinta |
| **D3** | **Cares amb accents** — **resolt el 7/11 (0.127.0)**: el dibuix d'un text preguntava a la cara només pels codis per sota de `0x7F` i ara li pregunta per **qualsevol byte**; la cara del llibre és `/fonts/dejavuserif-latin1.ttf` (**23 856 B, 232 glifs**) | Un llibre en català és ple de `à è í ò ú ç · « » — …`; tota la canonada de text és d'**un byte per caràcter** (`ttf::glyph_of(face, uint8_t code)`) | Fet amb `tools/ttf_latin1.py`, que retalla el DejaVu Serif i **aplana els glifs fets de peces** (el lector refusa un glif muntat de trossos: 55 glifs compostos, el més gran de 85 punts i 5 contorns). Queda el tokenitzador convertint UTF-8 → un byte (fase 2); les **tres cares del sistema segueixen sent ASCII** |
| **D4** | **Pintar un bloc de píxels en un canvas** — **fet el 7/11 (0.133.0)**: `ui::canvas_bitmap(slot, x, y, w, h, bits, stride, mode)`, quatre bits per píxel, que és el que `img::decode` i el canvas parlen | Les imatges del llibre surten del ZIP a la memòria i `canvas_image` llegeix un **fitxer** | Fet: una foto és una **còpia** i no una conversió |
| **D5** | **El text amb èmfasi** (A4) — **fet el 7/11 (0.129.0)**: `font::Ink` a les dues canonades del text (outlines i bits) i `canvas_text_styled` | Negreta i cursiva són a la llista de funcionalitats del paper | Fet a `lib/kernel/src/font.cpp` i `lib/kernel/src/ui.cpp`; quatre casos a `test/test_font` compten els rectangles |
| **D6** | **La mida de l'app** — **resolta el 8/11 (0.148.0 i 0.149.0) de les dues bandes**: **`require`** (0.148.0, una app en més d'un fitxer, cada un amb el seu chunk i el seu sostre, amb la política del nom al nucli) **i el sostre d'un fitxer a 98 304 B** (0.149.0, era 65 536); **el lector és quatre fitxers** —`reader.lua` **49 215 B** i **101 locals**, `chapters.lua` 8 722, `notice.lua` 3 609 i `library.lua` 2 865, o sigui **64 411 B** en total i el més gran amb **49 089 B** de marge— | L'app no hi cap i no es pot partir en mòduls | Fet: `require(name)` + `package.loaded` a `lib/luabind`, la política a `fs_ops.cpp`, i `kSourceCap` a 98 304. **El que no s'ha partit** (i per què) és a docs/75: la pàgina, el comptatge, el peu, les llistes i el menú comparteixen l'estat de l'app i partir-los vol dir una taula d'estat que toca cada línia —feina d'un torn propi, amb les proves corrent, si mai cal— **i un mòdul que no hi és no mata l'app** (1.1.50, l'amo: *«ara revisa el reader epub. no arrenca»*): els vuit `require` del capdamunt de `reader.lua` es demanen **un a un amb la seva resposta** (`pcall`), i el que falta es diu al vidre i a la consola (`reader: missing module(s), this page cannot read: look notes …`) i l'app s'acaba: abans, un disc amb l'entrada canviada i els mòduls no —el que deixa una actualització que només ha copiat un fitxer— moria dins del primer `require`, abans de la primera línia que dibuixa res, amb l'splash al vidre per sempre i cap paraula de per què. El cas `test_a_reader_without_its_modules_says_which_ones_and_ends` ho mesura |
| **D7** | **Els ajustos d'una app** (`prefs`) | El paper hi desa l'últim llibre i la unitat | Un fitxer a `/cfg` de l'app: res de sistema. **Acceptat per l'amo el 8/11** |

## 4 · Els dos maquinari, i les dues màquines de Lua

| Cosa | Paper | Aquí | Què vol dir per al port |
|---|---|---|---|
| Pantalla | 540 × 960 | 540 × 960 (D1, feta: la barra marxa quan l'app la demana) | cap diferència mentre el lector té la pantalla sencera |
| Caixa de text del paper | 508 × 801 | 500 × ~800 | la maquetació s'adapta sola: tot ve d'arguments |
| Cares | **sis, d'un bit, totes en negreta**, de 16 a 70 px | **TTF d'outlines** amb avanç per glif; les del sistema encara ASCII imprès, i la del llibre amb Latin-1 | A4 (èmfasi); D3 ja hi és per a la cara del llibre |
| Cares per app | — | **3** (`kMaxFaces`) | cos + títol + (res més): l'app del paper en fa servir dues |
| Memòria gran | PSRAM, capítol 1 MB, imatge 2 MB | `pal::extra_memory()`, **4 MB al Paper** | A5 |
| Màquina de Lua | 128 KB, 400 000 instruccions per callback | **4 MB al Paper** (diu el seu sostre), 128 KB a l'ATOM | el comptatge de pàgines de fons potser no cal; es mesura |
| Deflate | `core/deflate.h` | `lib/inflate` (raw, zlib, crc32) | A1 és **menys** feina que al paper |
| Imatges | des d'un fitxer (cal extreure) | **`img::decode` des de memòria** | B8 no cal per a les portades: es descodifiquen del bloc |

## 5 · Les fases, i què ha de provar cada una

| Fase | Què es fa | Què queda provat |
|---|---|---|
| **1** | **`lib/zip`** (A1) i el seu adaptador | Un zip de joguina fet a mà, un `stored`, un `deflate` de debò, un nom llarg, una entrada xifrada i una de ZIP64 refusades amb la seva frase |
| **2** | **`lib/epub`, el tokenitzador** (A2) — **fet el 7/11 (0.128.0)** | Paraules amb el byte, blocs, entitats (inclosa `&eacute;` i el rang C1), `script`/`style`/`head` fora, `br`/`hr` (dos seguits), imatges amb els tres costats, `b`/`i`/`sup`/`sub` niats, `<pre>` i les quatre marques de taula: **12 casos** |
| **3** | **Les cares amb Latin-1 (D3, feta el 7/11) i el text amb èmfasi (D5, fet el 7/11)** | `à` es pinta (fet: 54 px contra 75 px en una línia de prova, i la tinta de l'accent per sobre de la lletra); una negreta és un píxel més ampla i la línia no s'allarga; una cursiva biaixa de la fila de dalt a la de baix; un `sup` puja un terç de línia |
| **4** | **El paginador** (A3) — **fet el 7/11 (0.130.0)** | Les línies amb l'avanç de cada paraula (una cara de regla al test), l'aire de cada bloc i la seva cara, la sagnia de cita, el peu centrat, la imatge flotada amb banda, la que no cabe que obre pàgina, la reixa d'una taula de dues columnes i la capçalera subratllada, el final de pàgina que diu el byte i una pàgina que continua **des d'aquell byte**: 12 casos |
| **5** | **El llibre** (A5) — **fet el 7/11 (0.131.0)**, i el cau de la foto des de la 0.146.0 (C11) —, la imatge en un canvas (D4) i els grisos (A6) | Un `.epub` de joguina **escrit al disc del test** i obert pel camí de debò (fitxer → zip → capítol → tokenitzador → paginador amb la cara del llibre), un capítol inflat de 512 KB, una pàgina des d'un byte i la que comença en aquell byte: **4 casos** || **6** | **La porta de Lua** (B1–B8) | Les mateixes proves, però des d'un script: `run epub-probe` |
| **7** | **La pantalla sencera** (D1) — **feta el 7/11 (0.136.0)** | La vista passa a 540 × 960 des de la fila 0, la barra no es pinta, tres tocs la tornen (els sent el sistema i no l'app, tret del lector, que se'ls demana des de la 0.200.24 i els torna ell) i una app que s'acaba torna el vidre |
| **8** | **L'app sencera** (C1–C13) | El prestatge, un llibre obert, una pàgina girada, la posició desada i represa |

Cada fase és un commit amb la seva versió, les proves escrites i, si es poden executar, els números
mesurats. Les fases 1 a 6 no toquen l'app; la 8 és la que té el problema de mida (D6).

## 6 · Les decisions que són de l'amo

1. **La mida de les apps** (D6): **resolta el 8/11** — `require` (0.148.0) i el sostre d'un fitxer a **98 304 B**
   (0.149.0), i el lector partit en **quatre fitxers** (`reader.lua` 49 215 B, `chapters.lua`, `notice.lua` i
   `library.lua`). El que queda és, si calgués, l'estat compartit en una taula (docs/75).
2. **Com torna la pàgina** (D2): un objecte superfície o compondre dins d'un canvas de l'app.
3. **La pantalla sencera** (D1): **feta el 7/11 (0.136.0)** — l'app la demana amb `ui.full_screen(true)`, tres tocs la desfan i els sent el sistema (el lector se'ls demana des de la 0.200.24: els llegeix ell, i el que fan és tornar la barra i no tancar el llibre). **El lector no la demana en obrir** (corregit el 8/11, 0.151.11): és l'entrada `Full screen` del menú del llibre (C4), com al lector del paper, i l'arrencada viu sota la barra com qualsevol altra app. Demanar-la a l'arrencada feia que el sistema refés el canvas i rentés tota la pàgina abans que l'app hagués dibuixat res, i l'inici del lector eren **dues pintades de tot el vidre seguides** — la segona deixava el panell mut (mesurat el 8/11, docs/50).
4. **Els accents** (D3): **decidit el 7/11 (0.127.0)**: la cara del llibre és llatina i les tres del sistema
   no s'han tocat, perquè canviar-les canvia el que veu tothom i no fa falta per al lector. Si l'amo les vol
   llatines, és una ordre d'eina per cada fitxer (`tools/ttf_latin1.py`).
5. **El cau de miniatures** (C11): **resolt el 8/11 (0.146.0) sense `ui.image_save`** — l'escriu el sistema
   (`book::thumbnail`) i el format viu a `lib/img`, perquè una app no escriu al costat del llibre i una funció de
   desar superfícies no la demanava res més.
6. **L'ordre de tot el que queda, dit per l'amo el 8/11** (i és el que mana ara):
   1. **els tipus de lletra incrustats** de l'EPUB, TTF i WOFF (era un dels «no es porta» de §7);
   2. **l'EPUB de maquetació fixa** (`fixed-layout`);
   3. **SVG** com a imatge;
   4. **els catorze forats de maquetació**, i d'aquests **se'n parla al final de tot** («en parlarem al acabar
      tot això», literal).
   I a part: **B7 i B8** (les portes de `zip`) **sí que es faran** encara que el lector no les demani, perquè una
   altra app les vol —un **navegador d'arxius** obrint un `.zip`—; **D7** (`prefs` de l'app) queda acceptat; i la
   **verificació al vidre i l'execució de les proves** no es demanen ara: es tornen a preguntar **al final del
   desenvolupament de l'app de l'EPUB**.

## 7 · El que queda fora, i el que l'amo ha demanat que s'hi afegeixi

- **DRM** (Adobe, LCP): no és compressió, és un altre problema. Es refusa per nom, com al paper.
- **ZIP64**: un llibre que el necessita no cap en aquesta placa.
- **Els tipus de lletra incrustats de l'EPUB** — **fets el 8/11 (0.150.0)**: el llibre que porta la seva lletra es llegeix
  amb la seva lletra. El camí sencer: `lib/ttf` obre el **WOFF** (la capça de 44 bytes, el directori de vint per taula i
  les taules **zlib** que es recomponen en un sfnt, amb el `totalSfntSize` com a sostre), `kernel::book::font` treu
  l'entrada del zip i diu **per què** no pot quan no pot (un `WOFF2` és Brotli i aquí no n'hi ha, una cara de més de
  128 KB, una taula que no surt de la seva compressió), `ui::font_load_bytes` en fa una cara de les tres de l'app, i la
  porta és `epub.font(name)`. A l'app, `chapters.lua` treu del manifest els `item` de tipus lletra i el primer és el
  **cos**; la lletra del disc torna quan el llibre es tanca. **El que queda dit i no fet**: un llibre que en declara dues
  només fa servir la primera, perquè les tres places de cara d'una app són tres i el disc en vol dues (docs/30, docs/75).
- **L'EPUB de maquetació fixa** (`fixed-layout`): **es fa** (8/11), després dels tipus de lletra. La pàgina d'un llibre
  així és una imatge amb una mida i no un text que es reparteix, o sigui que canvia el motor de la pàgina i no el lector.
- **SVG** com a imatge: **es fa** (8/11), després de la maquetació fixa. No el llegeix cap dels dos sistemes i és un
  dibuix vectorial, no un mapa de bits: `lib/img` n'ha d'aprendre els camins i les formes que un llibre fa servir.
- Els catorze forats que el paper ja té llistats al seu `PENDENT.md` (CSS, justificat, partició de
  paraules, text vertical…) **no són regressions**: es porten tal com són, i **l'amo els vol tancats al final de tot**
  (8/11: «en parlarem al acabar tot això»), amb la seva pròpia llista.
