# 86 · Building the Android APK

The Android APK is the emulator on a phone (docs/85): the same kernel, the same Lua and the same
emulator HAL, with SDL2's own Android port for the window. This is what it needs, how it is built,
where the artifact lands, **how it is put on the phone** and what each failure means.

The build is **gradle's and the NDK's work and not the C++ compiler of this machine**, so it is not
the same door as `pio run -e emulator` —but it is asked in the same way, with a `pio run`— since
26/12/2026.

## What the machine needs

| What | Which one | Why |
|---|---|---|
| **A JDK that has `javac`** | **17 or 21** | Gradle 8.11.1 does not run on 25, which is the `javac` that a current Debian/Ubuntu has by default: `Unsupported class file major version` is the first line it says. `JAVA_HOME` says which one; `pio run -e android-apk` looks for 21 by itself when `JAVA_HOME` does not say it (docs/85) |
| **Android SDK** | `platform-tools`, `platforms;android-36`, `build-tools;36.0.0` | `compileSdk 36`, `targetSdk 36`, `minSdk 21` in `android/app/build.gradle` |
| **The NDK** | **exactly `28.2.13676358`** | `ndkVersion '28.2.13676358'` is pinned in the same file: the version is not a suggestion and another one is refused |
| **CMake** | **exactly `3.31.6`** | `externalNativeBuild.cmake.version '3.31.6'`: it is what compiles `libmain.so` |
| **Python 3** | any | `tools/android/make_assets.py` is a gradle task of the build |
| **SDL2 2.32.10** | one time, `tools/android/sdl2.sh` | The window of the emulator: its C sources become `libSDL2.so` and its Java classes (`SDLActivity`) are packed into the APK. It is not in the repository |

The SDK is found in `ANDROID_HOME` (or `ANDROID_SDK_ROOT`, or `android/local.properties` with
`sdk.dir=<path>`, which is the file this machine has and which is not committed). The packages are
installed with the `sdkmanager` of `cmdline-tools`:

```
sdkmanager "platform-tools" "platforms;android-36" "build-tools;36.0.0" \
           "ndk;28.2.13676358" "cmake;3.31.6"
```

Measured on this machine (26/12/2026): SDK at `~/Android/Sdk` with `build-tools` 35.0.0 and 36.0.0,
`platforms/android-36`, `ndk/28.2.13676358` and `cmake/3.31.6`; three JDKs, 11, 21 and 25, and the
one by default is **25**, which is the reason `JAVA_HOME` or the environment's own search matters.

## The one time before: SDL2

```
tools/android/sdl2.sh
```

It downloads SDL2 2.32.10 into `build/android/SDL2` and copies the Java side of the
`android-project` into `build/android/sdl2-java`. Both are generated and stay out of the
repository; once they are there the script does nothing. **Without them the build cannot end**: the
APK needs `libSDL2.so`, and `SDLActivity` is a Java class of SDL and not ours.

## The two doors, and they are the same command

### From PlatformIO — what the owner asked for

```
pio run -e android-apk
```

The environment is the last one of `platformio.ini`. It carries **no sources of this machine and one
target of its own**, `apk`:

```ini
[env:android-apk]
platform = native
targets = apk
build_src_filter = -<*>
lib_ldf_mode = off
extra_scripts =
    post:tools/android/build_apk.py
```

**Why it is not like the emulator**: `[env:emulator]` is `platform = native` too, but there the C++
of `src/` and `lib/` is compiled with the g++ of this machine and the `extra_scripts` before the link
assemble the disk (`make_disk.py`), check the permissions and the index of the apps
(`check_permissions.py`, `gen_index.py`) and choose the window (`select_gui.py`). Here nothing is
compiled by that g++: the work is gradle's, so the environment has **`targets = apk`** — PlatformIO
reads that option of the environment when no target is given on the command line — and the target is
what `tools/android/build_apk.py` adds with `env.AddCustomTarget`. `build_src_filter = -<*>` and
`lib_ldf_mode = off` are what leave the environment without a program to link.

What the script does, and nothing more:

1. It refuses to go on when `build/android/SDL2` is not there, with a line that says which script
   makes it (`tools/android/sdl2.sh`) instead of a gradle error about a missing directory.
2. It picks the JDK: `JAVA_HOME` when it has a `javac`, and otherwise 21 (then 17) from
   `/usr/lib/jvm`, `/opt/java`, `/opt/jdk` and the home — a JDK unpacked beside the SDK
   (`~/jdk-21-openjdk-amd64`, 28/12/2026) needs no root to be installed and no line of the shell to
   be remembered.
3. It runs `./gradlew assembleDebug --no-daemon --console=plain` in `android/`.
4. It prints the path of the APK and its size, and it answers with gradle's own code when gradle
   says no: a failed build of the APK is a failed `pio run`.

`--no-daemon` leaves no gradle of its own alive between two turns, and `--console=plain` is what
makes the log readable from a file (docs/80).

### By hand

```
cd android && ./gradlew assembleDebug --no-daemon --console=plain
```

With `JAVA_HOME` pointing at a 21 when the default one is 25 and the SDK found in `ANDROID_HOME` or
in `android/local.properties`. It is exactly the command the environment runs; the environment
exists so that the whole build of the project is asked the same way.

## What the build does

| Step | Who | What it leaves |
|---|---|---|
| `makeAssets` | gradle, `tools/android/make_assets.py` | `build/android/assets`: the disk (`data/` at its root, an empty `data/`, every app of `apps/` without the leavings `shots`, `shoots`, `source`, `sources`, `decks`) and the card (`card/decks/` with the decks of Card Kingdom without their sources and their prompts). **Everything is a copy**: the APK has no symbolic links and its assets are read-only (docs/85) |
| `externalNativeBuild` | CMake 3.31.6 and the NDK 28.2 | `libmain.so` for `arm64-v8a`: the same libraries the emulator environment compiles (`alarms`, `epub`, `hal`, `hal_emulator`, `img`, `inflate`, `ink`, `json`, `kernel`, `lua`, `luabind`, `lz4`, `pal`, `pal_host`, `qr`, `rle`, `ttf`, `zip`), `src/board_link.cpp`, the six bridges of the app (`android_device.cpp`, `android_gps.cpp`, `android_http.cpp`, `android_notifications.cpp`, `android_launcher.cpp`, `android_access.cpp`) and SDL2's own Android port as `libSDL2.so` |
| `packageDebug` | gradle | `android/app/build/outputs/apk/debug/app-debug.apk` |

The definitions of the C++ build are the ones of the emulator environment —
`LUNOK_GUI_SDL`, `LUNOK_GUI_BY_DEFAULT`, `LUNOK_HOME_APP="home_eink"`— so what is inside the APK is
the emulator that comes up with its launcher, board `android-device`, page measured from the screen
of the phone (docs/85).

**What the APK carries** (`unzip -l` of the artifact of 26/12/2026, 17 692 500 B):

| Inside | What it is |
|---|---|
| `lib/arm64-v8a/libSDL2.so` (2 162 352 B), `lib/arm64-v8a/libmain.so` (2 872 384 B) | The window and the system. `SDLActivity` loads the first and calls `SDL_main` of the second when the surface is ready |
| `assets/disk/...` | The disk of the phone, 641 files of 26/12/2026: `res/`, `epub/` and `apps/`. The tree `make_assets.py` assembles carries an empty `data/` for the apps to write in; a zip keeps no empty directory, so what is inside the APK are the files |
| `assets/card/decks/...` | The decks of Card Kingdom, on the card |

`MainActivity` copies those two trees into the private storage of the app **and again on every new
APK** —the stamp `filesDir/.disk-stamp` holds the `PackageInfo.lastUpdateTime`—, keeping what the
assets do not carry, which is what the apps wrote in `/data` (docs/85).

**What it costs**: the first build downloads Gradle 8.11.1 and AGP 8.10.1 into `~/.gradle` and
compiles `libmain.so` whole (77 objects of CMake). After that, a build with nothing changed takes
about twenty seconds on this machine —measured 26/12/2026: 21.7 s, `BUILD SUCCESSFUL`— and what it
repeats is whatever an edit of the repository touched.

## Getting it onto the phone

`adb` is the one of the SDK —`~/Android/Sdk/platform-tools/adb` on this machine, and on `PATH` when
the `platform-tools` are in it. Everything below is done once per phone and per build.

### 1 · The phone has to allow this machine (one time)

1. **Developer options**: Settings → About phone → tap *Build number* seven times; the entry appears
   in Settings → System (or Settings → Additional settings).
2. **USB debugging**: on in the developer options.
3. **Instal·lació per USB** (*Install via USB*): the switch of a HyperOS/Xiaomi phone that has
   nothing to do with USB debugging. Without it the install is refused with
   `INSTALL_FAILED_USER_RESTRICTED` even though the phone is listed and the key accepted.
4. **The cable must carry data**: a charging cable shows the phone's battery charging and nothing
   else. On the phone, after plugging it in, choose **File transfer (MTP)** and not "charging only".
5. **The key of this machine**: the first time `adb` sees the phone, the phone shows *Allow USB
   debugging?* with the RSA fingerprint of this computer — **Allow** (and *Always allow from this
   computer* if it is there). Until that is touched, `adb devices` says `unauthorized`.

### 2 · Is the phone seen

```
adb devices
```

| What it prints | What it means |
|---|---|
| `c6lzdy9d7xfavsyh	device` | The phone of this run, ready |
| `…	unauthorized` | USB debugging is on and the key of this machine has not been accepted on the screen of the phone |
| `…	no permissions` | the USB device is of another user of this machine (a udev rule of Android, out of this document) |
| **nothing** | the phone is not in ADB mode: charging-only cable, "USB for charging" chosen on the phone, or USB debugging off. **An HONOR ELP-NX9 of 26/12/2026 was in this state**: `lsusb` showed only its MTP and mass-storage interfaces until USB debugging was turned on |

The two phones this has been tried on (26/12/2026):

| Phone | Android | Serial |
|---|---|---|
| Xiaomi 2312DRAABG | 15, SDK 35 | `c6lzdy9d7xfavsyh` |
| HONOR ELP-NX9 | 17, SDK 37 | `AE6RUT4802002243` |

### 3 · The install

```
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

`-r` reinstalls over the app that is there and keeps its data —the `/data` of the apps, the settings
of the board—, which is what a person wants when trying a build of the same app. The answer is
`Performing Streamed Install` and `Success`. **With two phones connected the command needs `-s`**:

```
adb -s AE6RUT4802002243 install -r android/app/build/outputs/apk/debug/app-debug.apk
```

The package is `org.lunokos.emulator` and its label on the phone is **lunokOS**.

### 4 · The first start

Open **lunokOS** from the drawer of the phone. It boots the board with the launcher (`home_eink`,
`LUNOK_HOME_APP`) on the page it measures from the screen: `--board android-device` (docs/85). From
this machine the same door is:

```
adb shell am start -n org.lunokos.emulator/.MainActivity
```

**It can also be the home screen of the phone**: the activity carries the `HOME` intent, so the
system offers lunokOS where the person chooses the default home (Settings → Apps → Default apps →
Home app). That is what makes it answer the home button of the phone like a launcher.

**On every new install the disk and the card are copied again** into the private storage of the app
(`MainActivity`, the stamp `filesDir/.disk-stamp` with the `PackageInfo.lastUpdateTime`), keeping
what the assets do not carry, which is what the apps wrote in `/data`. So an app changed in the
repository reaches the phone with the next `install -r`, and nothing has to be cleared by hand.

### 5 · The three switches that are Android's and not ours

They are asked for from the board's own pages, and the system keeps them (`docs/85`):

| What needs it | The app of the board that asks | Where the phone keeps it |
|---|---|---|
| **The notifications** | `Notifications` → `notif.ask()` opens *Device & app notifications* | Settings → Notifications → Device & app notifications → **lunokOS** on. `adb shell settings get secure enabled_notification_listeners` says whether it is |
| **A picture of the screen** (`AccessibilityService.takeScreenshot`) and **the tree of the windows** (`getRootInActiveWindow`) | `Screenshot` and `Phone UI` → `access.ask()` opens *Accessibility* | Settings → Accessibility → Downloaded apps → **lunokOS** on, with its sentence *Lets the lunokOS board take a picture of the screen of this phone*. `adb shell settings get secure enabled_accessibility_services` |
| **The GPS** | nothing to ask: the **permission dialog of the system** comes up the first time the app starts (`ACCESS_FINE_LOCATION`, `MainActivity`) | Settings → Apps → lunokOS → Permissions → Location → *Allow only while using the app* |

The first two are **off after an install**: an app can open the switch but cannot set it. Both
phrases of the two `adb shell settings get …` are how the question `does the phone see us` is
answered without touching the phone. On the two phones of 26/12/2026 the notification listener was
given on the Xiaomi and neither of the two was on the HONOR.

**And the switch can say «on» over a service the phone has not bound** (27/12/2026, the owner: *«l'app phoneui
funcionava ahir, ara no...si polso home, no fa res»*): when the process of lunokOS is killed —the memory killer of the
phone does it on its own— Android puts the accessibility service in its list of **crashed services** and does not bind
it again until the person turns the switch off and on. `adb shell settings get secure enabled_accessibility_services`
still says the service is on, and `dumpsys accessibility` is where the truth is:

```
Crashed services:{{org.lunokos.emulator/org.lunokos.emulator.HostAccessibility}}
Bound services:{…}          ← lunokOS is not there
```

With the service unbound every door answers nothing: `access.tree()` gives no tree and `access.global()` returns false,
which is why the key `Home` seemed dead. **Writing the same list twice from `adb` is the way back** without touching the
phone —take the name out of `enabled_accessibility_services` and put it back— and `access.caps().bound` is what tells the
two pages (`Phone UI` and `Screenshot`) to say «Android has not bound it: open the settings, turn it off and on»
(docs/30, docs/50).

### 6 · The disk and the card of the phone

The board's disk is the private storage of the app —`filesDir/disk` is `--flash`, `filesDir/state` is
`--state`, the two things `MainActivity.getArguments()` passes with the board and the glass—, and
**the card is a folder of the phone**, the `--sd` of the same array:

```
/sdcard/Android/media/org.lunokos.emulator/sd
```

It is under `Android/media` and not under `Android/data` on purpose: that one is hidden from the
file managers and from MTP since Android 11 and this one is not, and an app reaches its own
`Android/media/<package>` with no permission at all. **A file put there by the file manager, by the
PC over MTP, or with `adb push`** is seen by the kernel at once:

```
adb push a_deck /sdcard/Android/media/org.lunokos.emulator/sd/decks/
```

### 7 · When the install does not go

| The line | What it means | What to do |
|---|---|---|
| `error: no devices/emulators found` | `adb` sees no phone | the step 2: the cable, *File transfer*, USB debugging |
| `error: device unauthorized` | the key of this machine is waiting on the screen of the phone | touch **Allow** on *Allow USB debugging?* |
| `INSTALL_FAILED_USER_RESTRICTED` | a HyperOS/Xiaomi phone with **Instal·lació per USB** off | turn it on in the developer options |
| `INSTALL_FAILED_UPDATE_INCOMPATIBLE` | the app installed has another signature | `adb uninstall org.lunokos.emulator` and install again — it takes the disk of the phone with it |
| `INSTALL_FAILED_INSUFFICIENT_STORAGE` | the phone is full | free something: the APK is 17 692 500 B and its assets are copied into `filesDir` on the first start |

### What is left on the phone

**An app that closes itself the moment it opens is a bridge of Java whose signature moved** (26/12/2026): the C++ side
looks its method up with `GetStaticMethodID` and a **string of the signature** — the body and the headers added to
`HostHttp.fetch` left that string with the eight arguments it used to have, and the phone said
`java.lang.NoSuchMethodError: no static method "Lorg/lunokos/emulator/HostHttp;.fetch(...)I"` at `nativeHttpInit`, in
`MainActivity.onCreate`, and the system put the launcher back. The signature has to be the one the Java method has
**now**: `(Ljava/lang/String;Ljava/lang/String;ZZLjava/lang/String;IJLjava/lang/String;[B[Ljava/lang/String;)I`
for the `fetch` of today. Nothing of the C++ build says so and no suite of the PC can see it: the class and the method are
found on the phone or nowhere. `adb logcat -d | grep -i "NoSuchMethod\|FATAL EXCEPTION"` is the way to it.

**A page that takes the phone down with it when it sends a request** (27/12/2026, the owner: *«pots mirar el log ?
peta al enviar»*): the log said `JNI DETECTED ERROR IN APPLICATION: input is not valid Modified UTF-8: illegal
continuation byte 0x20` and `Process … exited due to signal 6`. `NewStringUTF` of JNI takes **Modified UTF-8** and ART
aborts the process on a byte that is not —and the text of this system is one byte a character, so the `é` of a
conversation is 0xE9 followed by a space—. Two doors, and both are shut: **the body of a POST travels as `byte[]`** and
is never a `String` (a JSON of the service is UTF-8 and a String would re-encode it through Modified UTF-8 for
nothing), and **what is left as a `String`** —the URL, the agent, the cert, the out path and the headers— goes through
`as_java_text`, which leaves a valid UTF-8 sequence as it is and writes `?` where a byte is not (a URL of an accent is a
`?`, a dead phone is worse). The app, for its part, sends **UTF-8**: `from_the_glass` turns the letters of the glass
back into the two bytes they came from (`apps/chat/README.md`).

**The title of the window is on the left of the strip, after the hour** (27/12/2026, the owner: *«A la barra del
sistema hi ha un notch, l'ignorarem per ara, però el que si farem es posar el títol de la finestra a l'esquerra, rera
l'hora amb un espai prudencial»*): on `android-device` the strip of the system writes the name of the page where it
begins —`kPhoneTitleGap`, twenty rows— and not centred in the room between the hour and the charge, which is what a
board of paper does; the notch of the glass is nobody's yet. It goes with the other changes this board has in the
strip: the air of the two ends, the band of the bottom that does not exist, the two cards that do not open and the two
radio marks that only say «in use» (docs/50).

**And the two radio marks of the phone say «in use»** (27/12/2026, the owner: *«Ningú està utilitzant bluetooth i veig
l'icona a la barra de tasques... si solucionem això, hi haurá lloc per el gps»*): on `android-device` the three radios are
Android's and are on whatever the store says (docs/50), so a fan and a rune that only said «there is a radio» were two
marks that lied on a phone where nobody is using either. The fan is lit while the phone **has a network** —`net::is_up()`,
which is Android saying the phone is on one; «a request on the wire» was the first reading and it left a person connected
to a wifi with no fan at all (27/12/2026, the owner: *«revisa perqué no surt l'icona wifi a la barra de sistema amb
android i la wifi conectada»*)— and the rune while somebody is at the other end of the radio or a host side is up. **The
sight of the sky comes out of the camera hole with
it**: with the two lit, the icon of the GPS landed at the middle of the top edge —`DisplayCutout` of the phone is
`Rect(512, 0 - 568, 111)` of its 1080 pixels of width and the glyph is 542..583, so two thirds of it were under the
hole—, and with them dark it stands at 352..377 of the 540 rows of the model (docs/50).

**The three radios are switched in Android's own panel** (27/12/2026, the owner: *«Han d'estar en "on" (permetre) ja que
android disposa del seu panell desplegable superior propi amb els seus killswich de les radios i gps. Sería confús usar
ambdós alhora»*): on `android-device` `cfg::wifi_on()`, `cfg::bt_on()` and `cfg::gps_on()` are **true whatever the store
holds**, and `cfg wifi off`, `cfg bt off`, `cfg gps off` (or the three keys of the system's panel) write a line in the log
and change nothing —two panels over one radio is a person closing it in the phone and finding «no app may use the
radio» said by a switch they cannot see— (docs/30, docs/50).

**The microphone of the phone** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop tinguis l'audio
(mono) l'envíes a deepseek»*): `HostAudio.java` records with an `AudioRecord` at the rate the kernel asks for —16 000 Hz,
one channel, sixteen bits a sample, the source `VOICE_RECOGNITION` (the gain comes up and the noise of the room goes
down; `MIC` is the fallback of a phone that will not open it)— on a thread of its own, because `read` waits for sound and
the thread of the page cannot, and keeps the samples in one array that the kernel reads as it turns (`android_mic.cpp` →
`emu::MicBridge` → `hal::IMicrophone` → `kernel::microphone` → the `mic` table of Lua). The permission is `RECORD_AUDIO`,
asked for at the start with the one of the location: without it the recorder opens nothing and `mic.caps().allowed` says
so. **And the body of a POST on this build is half a megabyte** (`LUNOK_POST_CAP`, 524 288): the sound goes out inside
it, and fifteen seconds of speech —the ceiling of one recording— at sixteen thousand hertz are four hundred and eighty
thousand bytes (docs/30, docs/50, docs/86).

**And the board keeps running when the phone puts the app behind** (27/12/2026): SDL2 blocks its event loop while the
activity is paused, so the kernel stopped dead about two tenths of a second after another app came to the front —which
left the door of the events useless, because **the window in front of the phone is another app only while this one is
behind**— (seen on the phone: the agent of `Phone UI` sent `launcher.run('com.android.settings')` and the log stopped).
`gui_open` of `gui_sdl.cpp` sets `SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0")` **before `SDL_Init`**, on Android
only: the loop goes on, the page keeps reading the tree of the phone and the events leave the board while it is behind
(docs/30, docs/85). **And a page that is behind cannot start an activity of its own**: `launcher.run` of the own package
answers «done» and Android aborts the launch —`Abort TransitionRecord … of invisible launch`—, so the way back is the
system's `back` until the board is the window in front again (docs/30, docs/85).

**The tree of the windows and the events** (27/12/2026, the owner: *«Usem les funcions d'asistencia d'android per obtenir
l'estructura de les apps i poder interactuar amb els controls UI enviant-los events. També servirà perqué un LLM gstioni
el teléfono»*): the same `AccessibilityService` (`HostAccessibility.java`) answers `tree()` with the walk of
`getRootInActiveWindow()` —one line per node, with its rectangle in the pixels of the phone and the flags of what it can
be told to do— and `act(id, what, words)` and `global(what)` with `performAction` and `performGlobalAction`. **The words
of `set_text` cross as `byte[]` and not as a String**, for the same reason the body of a POST does: the glass of this
board is Latin-1 and a String that is not Modified UTF-8 aborts the app (docs/85). The service declares
`canRetrieveWindowContent` and `flagReportViewIds`, so `getViewIdResourceName()` answers with
`com.android.settings:id/title` and not with null (docs/30, docs/50).

**And the language model of `Chat` drives the phone with that same door** (27/12/2026): the agent mode of Chat has the
same eight doors as tools (`android_caps`, `android_ask`, `android_apps`, `android_open`, `android_tree`, `android_act`,
`android_global` and `android_return`), so the eight tool calls of the model walk the phone as `Phone UI` proved it
by hand: the manifest of Chat asks for `access` and `launcher` and the tree is read only while lunokOS is behind another
app, which the SDL hint keeps running (docs/30, docs/85, `apps/chat/README.md`).

**Ogg Opus** (27/12/2026, the owner: *«I no pot ser que android tingui ja la possibilitat de rebre en opus?»*): on Android
10 and on —API 29— `HostAudio.java` records with a `MediaRecorder` of `OutputFormat.OGG` (Opus in an Ogg container) and
`AudioEncoder.OPUS`, mono, **twenty-four kilobits a second** and sixteen thousand hertz asked, which the encoder turns
into forty-eight thousand inside: **forty-five kilobytes for fifteen seconds** instead of four hundred and eighty, the
container a voice note of WhatsApp or Telegram carries. `MediaRecorder` writes a file (`voice.ogg` in the cache of the
app) and a file is only whole when the recorder closes, so `mic.pump()` counts the time the recorder has been open
instead of reading samples; on `stop` the file is read into the block of the kernel and `mic.sound()` gives it as it is,
with `mic.caps().format` worth `"ogg"` and the part of the form called `voice.ogg` with `audio/ogg`. **A phone of before
Android 10 keeps the `AudioRecord`** of the section above —the APK is `minSdk 21`— and its WAV, so both paths live in the
same class and the kernel asks `IMicrophone::opus()` which one it has (docs/30, docs/50). **Eight thousand hertz was the first try and the owner heard badly**
(*«Diría que no m'entén gaire bé... quina qualitat usen telegram o whatsapp?»*, 27/12/2026): it is the telephone band, the
consonants live above four thousand hertz, and a recogniser is tuned to the wideband of a voice note —WhatsApp and
Telegram send Opus, mono, 16 000 hertz—. **The service lists no Catalan**: a phrase said in Catalan is written down as the
nearest language it knows, and that is the ceiling of the transcription and not of the sound (docs/30).

**Where the logs of the app are** (27/12/2026, the owner: *«podem veure els logs de l'app en alguna banda?»*):
`adb logcat -s lunokOS`. There are two things behind that tag:

- the failures of the Java side of the bridges —the notification listener that cannot be asked for, the screenshot that
  did not become a PNG, the disk that could not be copied, `TMPDIR`—, because each of them is
  `android.util.Log.e("lunokOS", …)` in the code of `android/`;
- **the console of the kernel**, whole: the boot, the `[I][NET]` and `[D][UI]` lines, the `console.print` of a page and
  the errors of the interpreter. A phone keeps no `stdout` of an app —it is the stdout of `libmain.so`, which goes to
  `/dev/null`— so `android_log.cpp` takes the two descriptors for a pipe of its own when the activity is born
  (`nativeLogInit`, the first thing of `onCreate`) and a thread of the bridge reads it and writes every line to logcat,
  cut at a line of 1536 bytes. `stdout` and `stderr` are line buffered there, or the lines of the boot would wait in a
  buffer the size of a page. The same run with the emulator's own console is `pio device monitor` on a board and the
  terminal on the PC (docs/85).

## When the build fails

| The line | The cause | What to do |
|---|---|---|
| `Unsupported class file major version` or `invalid source release`, from gradle | the `javac` of the machine is 25 | `JAVA_HOME` at a JDK 21 (or 17): `pio run -e android-apk` finds it alone, by hand it is given |
| `android-apk: there is no build/android/SDL2: run tools/android/sdl2.sh first` | SDL2 was never downloaded | `tools/android/sdl2.sh` |
| `SDK location not found` | no `ANDROID_HOME` and no `sdk.dir` | one of the two, pointing at the SDK |
| `NDK not configured` / `CMake … 3.31.6 was not found` | the versions the project pins are not installed | the `sdkmanager` line of *What the machine needs* |
| a C++ error that mentions `__ANDROID__`, appearing only here | the phone branch is not compiled on the PC: a platform build never sees it (the `char[2][32]` vs `const char* const*` of 26/12/2026) | fix it in the phone branch and build again: the PC suite cannot find it |

The failures of **putting it on the phone** are the table of *Getting it onto the phone*, §7.

## What a build of the APK does not do

- **It compiles nothing of the ESP32 and nothing of `src/`** with this machine's g++: the six boards
  are their own `pio run` (docs/80).
- **It does not assemble a disk of the PC**: `make_disk.py` belongs to `emulator` and `test`, and the
  APK's disk is gradle's `makeAssets` (docs/85).
- **It does not touch the card of the phone** beyond the decks the assets carry: the folder
  `/sdcard/Android/media/org.lunokos.emulator/sd` is a place a person fills with a file manager, MTP
  or `adb push` (docs/85).
