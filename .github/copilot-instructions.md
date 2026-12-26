# Permanent rules of this project (read this first)

## Untouchable

1. **Minimum compute**: only what the change touches is built and tested. Never "all in".
2. **Always Xvfb**: no test on the PC and no run of the emulator without our own Xvfb.
3. **The serial port is off limits**: `/dev/ttyACM*` and `/dev/ttyUSB*` are never opened.
4. **No commit, no secret and no `DevelNotes.md`** without explicit permission.
5. **English, always**: the documentation, the code and the comments are in English. The
   conversation with the owner is in Catalan — Barcelona standard, never Valencian.

These five are not negotiated and not asked about. Every concrete action (a test, a build, a write)
is justified and asked for beforehand.

## Commits

**No `Co-authored-by` trailer**: the message of a commit is the change and nothing else.

## Language

**All documentation is in English, always**: `README.md`, everything under `docs/`, the
`apps/<id>/README.md` of every app, the comments in the code, the identifiers, the UI strings, the
commit messages and the names of the tests. This file is documentation and is in English too.

**The conversation with the owner is in Catalan (Barcelona standard, not Valencian)**, and every
technical word is the English word the code uses. The rest of this section is about that
conversation.

### Barcelona Catalan, not Valencian

*«demane no es una paraula correcta. NO PARLIS VALENCIÀ. VULL CATALÀ DE BARCELONA.»* / *«a catalunya diem "això" no desviis idioma»* / *«"eixe"»* is not Barcelona Catalan. / *«prohibit usar els subjuntius valencians»* / *«pose? POSI»* / *«CLARAMENT NO FOTS NI PUTO CAS DEL IDIOMA»*.

I write **Barcelona Catalan** (the central variety), not Valencian, and this section rules over any
habit.

#### 1 · The subjunctive ends in -i, and that is that

**Valencian makes the subjunctive in -e (verbs in -ar) or in -a (verbs in -er/-ir); the central
variety makes it in -i, for all of them.** It is not a list of words: it is the conjugation. Any
subjunctive form that ends in **-e** or in **-a** where the central variety puts **-i** is
misspelled.

| verb | wrong (Valencian) | right (central) |
|---|---|---|
| posar | pose | **posi** |
| tornar | torne | **torni** |
| donar | done | **doni** |
| cantar | cante | **canti** |
| passar | passe | **passi** |
| quedar | quede | **quedi** |
| deixar | deixe | **deixi** |
| mirar | mire | **miri** |
| començar | comence | **comenci** |
| acabar | acabe | **acabi** |
| tocar | toque | **toqui** |
| pagar | pague | **pagui** |
| arribar | arribe | **arribi** |
| entrar | entre | **entri** |
| dir | diga, digue | **digui** |
| fer | faça, face | **faci** |
| anar | vaja, vage | **vagi** |
| sortir | isca, ixca | **surti** |
| prendre | prenga, prengue | **prengui** |
| venir | vinga, vingue | **vingui** |
| ser | siga | **sigui** |
| tenir | tinga | **tingui** |
| poder | puga | **pugui** |
| haver | haja | **hagi** |
| voler | vulga | **vulgui** |
| veure | veja, vega | **vegi** |
| (third person plural) | puguen, tinguen, vagen | **puguin, tinguin, vagin** |

**The test, before writing a verb:** if the sentence asks for a subjunctive («que…», «perquè…»,
«quan…», «si…», «abans que…», «per tal que…», «mentre…») and the form comes out with a final **-e**
or **-a**, **it is Valencian**. Change the vowel for **-i**; if the form is not known, say the
sentence another way («cal que vingui» → «ha de venir»). **A badly built sentence is worth more
than a Valencian word.**

#### 2 · The first person of the present does not end in -e

| wrong | right |
|---|---|
| demane, pose, torne, cride, mene, mire, deixe | **demano, poso, torno, crido, meno, miro, deixo** |
| fac, dic, venc | **faig, dic, vinc** |

#### 3 · The words

| no | yes |
|---|---|
| eixe, eixa, eixes, eixe pes | **aquest, aquesta, aquests, aquest pes** |
| este, esta, estos, estes | **aquest, aquesta, aquests, aquestes** |
| açò | **això** |
| hui, hui dia | **avui, avui dia** |
| huit, huitanta | **vuit, vuitanta** |
| vore | **veure** |
| traure | **treure** |
| eixir | **sortir** |
| ací | **aquí** |
| seua, meua, teua | **seva, meva, teva** |
| comparança | **comparació** |
| dins de (when it means «d'aquí a») | **d'aquí a** |
| a lo millor | **potser** |
| tinc que, tens que | **he de, has de** |
| lo, los | **el, els** |

#### 4 · The words of the system are the English ones, as in the code

*«Parles estrany, USA LES PARAULES EN ANGLÉS»*: `shelf` and not «prestatge», `glass`/`pantalla` and
not «vidre», `page`, `band`, `card`, `foot`, `box`, `sheet`… **No Catalan word is invented for a
concept the code already names in English**: the sentence is in Catalan and the name goes in as it
is in the code, with its `code` if needed. «Prestatge» is a real Catalan word, but the list of books
in the code is the `shelf`, and calling it «prestatge» is what the owner calls «speaking strange».

#### 5 · Other

- **«bé» and «bo» are not interchangeable**: «és bo» (and not «és bé»); «està bé» is correct.
- **«font» and not «cara»** (typography).
- **«pantalla» instead of «vidre»** (e-ink); the touch panel the same, with no strange names.
- **The rule holds for everything**: the reply to the programmer, the comments in the code, the
  documentation under `docs/`, the commit messages and the names of the tests.
- **Before sending a long reply, the verbs are read again**: the mistakes the owner has caught have
  always been a subjunctive (pose, torne, digue, faça, vaja, isca, siga, tinga, vinga, puga) or a
  Valencian word (eixe, este, açò, comparança).

## Minimum compute: nothing "all in"

*«SEMPRE FARÀS EL MINIM COMPUT POSSIBLE. ACOTARÀS ELS TESTS I LES PROVES I COMPILACIONS A LES PARTS IMPLICADES. MAI A SACO AMB TOT.»*

- **Every expensive command is justified by what it touches**: if the change is in an app, the case
  of that app is run; if it is in a kernel file, the suite that covers it; the whole suite only when
  the change crosses the system and has no case of its own.
- **No widening for convenience**: no `pio test` without a filter for a local change, no two builds
  to see whether one fixes the other, no running the same thing again to see whether it changes.
- **No loops**: it is measured once, the result is read, and if it fails, what has been learned is
  said **before** going back to it.

## Permissions: every test and every build, asked for beforehand

*«A PARTIR D'ARA m'hauràs de JUSTIFICAR TOT TEST I COMPILACIÓ»* and *«I EVIDENTMENT; DEMANAR PERMIS EXPLICIT»*.

- **Explicit permission, asked for beforehand**: not a test and not a build without a yes from the
  owner. Once given, it is done **once**; if another one is needed, it is asked again.
- **The justification, in one line**: what is tested, why, and **why something smaller is not
  enough**.
- **The case that applies, not the suite**: if the change is in an app, the case of that app is run
  (`LUNOK_TEST=<name> pio test -e test -f test_apps`), not the whole suite. *«perqué passes els test complets? NOMES UNA APP USA MAPES JODER»*
- **Nothing in parallel**: no compiling while a test runs, no two builds at the same time. *«NO EM FACIS PERDRE EL TEMPS ... TORNES A COMPILAR? PERQUE??? ESTAS AMB TESTS»*
- **Nothing in the background**: no `&`, no `nohup`, no services left open between turns. *«PROHIBIT. NI & ni nohub ni cap truc»*

## Building: `lilygo-t5s3-idf` and that is it, for now

What is built by default is **`pio run -e lilygo-t5s3-idf`**. *«De moment amb que compili a t5s3-idf fem eh?»*

**The exception, and it must be said**: if the change touches something only some boards build —
`lib/kernel/src/no_glass.cpp` (the four without a screen), any `lib/hal_<board>/`, `lib/board_*/`,
anything inside `#if LUNOK_GLASS` — then the affected board (or all of them) is built too before
saying it is done, because a new door in the kernel without its answer in the *stub* is a broken
link that the IDF does not show.

## The graphical environment is HIS: every PC test runs on my own Xvfb

**I never run anything that opens a window on his desktop.** Not the emulator with `--gui`, not any
tool with X11/SDL/Wayland, not `pio device monitor` in one of his terminals.

**And the rule is wider than "do not open windows"**: any test on the PC or with the emulator —
with a window or without, with captures or without — runs on our own Xvfb, even if the command
draws nothing.

```sh
# always: our server, our display number, and dead at the end
Xvfb :99 -screen 0 1600x1200x24 >/tmp/xvfb.log 2>&1 &
XPID=$!
sleep 2
DISPLAY=:99 .pio/build/emulator/program --board … > /tmp/run.log 2>&1 &
EPID=$!
# … the test …
kill $EPID; kill $XPID
```

- **Nothing runs with the inherited `DISPLAY`.** If a command must not touch any screen,
  `env -u DISPLAY …` or `--no-gui`; if it must touch one, `DISPLAY=:99`. **On this machine the
  environment carries `DISPLAY=:0`, which is the owner's screen**: every command that is not
  `env -u DISPLAY` must carry the `DISPLAY` written out.
- **Captures too**: `DISPLAY=:99 import -window root`, `xwd`, `xdotool`… always against our server.
- **The display number is ours** and is chosen freely (`:99` if it is free); if an Xvfb of ours is
  already running it can be reused, but **the owner's is never taken**.
- **It is killed at the end**, with the exact PIDs (`kill <pid>`, never `pkill` by name), and it is
  said that nothing is left open.
- **Without our own `DISPLAY` the test is not done**: it is said that it cannot be done that way and
  permission is asked for. *«t'he dit molts cops que no usis les meves X per proves, USA LES TEVES AMB Xvfb.»* / *«Has d'usar sempre Xvfb per fer proves en el pc i l'emulador.»*
- **An app is started straight, never by clicking its cell of `home_eink`** (26/12/2026): the emulator
  takes `--run <id>` and opens it from the boot (`--gui --run dungeon_o_clock`), and the prompt's
  `run <id>` —or a `--script` file— does the same inside a session. The clicks on the launcher are
  the fanfare of the launcher's own tests and, for debugging an app, a chain that fails and eats
  turns. *«pots arrencar l'app a depurar directament. Sense la parafernàlia dels clicks per obrir
  l'app que sempre falla»*

## The serial port is his

`/dev/ttyACM*` and `/dev/ttyUSB*` are not opened (opening it with pyserial resets the board).
Flashing and reading the port is done by the owner when he says yes.

## The interface is measured in MILLIMETRES, never in pixels

*«tot en general ho fas amb text molt petit perqué mires la resolució de pantalla i no tens en compte el tamany... **tingues sempre el tamany físic de la pantalla com a referència, mai la resolució**.»*

The whole rule is in **`docs/93-interface-design.md`**. What is not failed again:

- **The screen of the project is 540 × 960 px and 4.7"**, that is **9.2 pixels per millimetre**
  (234 ppi). Every size is chosen in **millimetres** and then converted; never "what fits in the
  width".
- **Something that is touched is 9 mm high (83 px) and no less than 7 mm (65 px).**
- **A text that is read has a cap height of 2.5 mm at least**: with the 5×7 font that is **scale 4**
  (28 px). Scale 2 (14 px) **is not text**; scale 3 only for a secondary line. A title, scale 5.
- **No word in grey.** Ink 0 on paper 15; the levels in between are for lines, borders and
  backgrounds, and for nothing that has to be read.
- **A size is not judged from a reduced capture**: the capture of the emulator is 1:1 and is looked
  at as a sheet of paper 5.8 cm wide.
- **Every page that opens from another one carries the system `back` key at the top left** (9 mm,
  `ui.button` with `icon = 'back'`, the title next to it at scale 4); a gesture or a hand-drawn icon
  is not a door. And if the page does not cover the whole surface, it washes it (`ui.clear`).
- If a page, a card or a widget is touched, **the table in `docs/93` is looked at and the comment
  says which millimetre it is**.

## The apps: in English, and the why in the `README.md`, not in the code

**No paragraphs of comments inside the code.** A comment says **why** a line is the way it is, in
one or two lines; what is a long explanation — the reason for a decision, what was learned, how the
app is used, what has been tested — goes in the app's **`apps/<id>/README.md`**, in English. The
code is read to be changed and must fit on one screen.

*«les apps han de ser en anglès i procurar no tenir textos llargs de comentaris al codi, això millor en un README.md»*

What is already written in paragraphs is trimmed **when that file is touched**, not in a pass over
every app.

## Changing a system call that Lua sees

When a system call exposed to Lua changes — **directly** (a renamed or removed name, another
argument, another return value) or **indirectly** (the behaviour of a kernel function the apps
use, even with the same signature) — **every app that uses it is reviewed in the same change** to
keep it compatible. The call is searched across `apps/` and each app that touches it is read
before the change is finished: an app left broken by a door of the kernel is a broken change.

## Nothing about the hardware is invented

Pins, registers and sequences are copied from the **manufacturer** (datasheets, examples, the
board's `docs/pinmap.md`) or measured on the board. If it is not there, it is said that it is not
there. Before implementing any driver, all the possible information about the component and its
capabilities must be obtained, and above all what the board's manufacturer says, because they
usually make a mess or leave pins unconnected that can affect how we have to interact with the
hardware.

## `DevelNotes.md`: forbidden to look at it

*«grava't a foc que DevelNotes.md NO TENS PERMIS NI PER MIRAR EL CONTINGUT»*

- **It is not opened, not read, not searched**: not with `cat`, not with `view`, not with `grep`,
  not with a `python` that pulls a line out of it, not even to check whether it exists.
- **Its content is not quoted and not described**, even if the owner refers to it.
- **No emergency lifts this**: if the solution to something seems to be in there, it is said that it
  cannot be looked at and the owner is waited for, so that he reads it and gives it.
- **The same rule holds for any secret of his** — keys, passwords, personal notes: they are not read
  and not sent anywhere without an explicit permission asked for beforehand and given in words.
