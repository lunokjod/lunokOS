// Hardware abstraction layer.
//
// Interfaces only: this library has no sources worth speaking of. Each board is
// its own library (hal_atom, hal_emulator) and implements what it really has.
// A board that lacks a device returns nullptr and leaves the capability off.
#ifndef LUNOK_HAL_HAL_H
#define LUNOK_HAL_HAL_H

#include <stddef.h>
#include <stdint.h>

// **What a board has is said twice, and each way answers a different question** (0.179.9): `kCapDisplay` below is the
// answer of a *running* system —a board that has the panel and has booted it—, and `LUNOK_GLASS` of its `board/identity.h`
// is the answer **the compiler** gets, which is what decides whether the page, the reader and the faces are built at all
// (`#if LUNOK_GLASS` in the kernel, in the bridge and in the shell). The header is included here so that no file has to
// remember it, and a board that forgets to say which of the two it is does not build instead of building a system with no
// page and no word about it (docs/50, docs/75).
#include "board/identity.h"
#if !defined(LUNOK_GLASS)
#error "board/identity.h has to say LUNOK_GLASS (0 or 1): whether this board carries a glass"
#endif

// **The LoRa radio, which is an interface and nothing more** (0.192.49): it lives in a header of its own because it has its own vocabulary —a
// reception configuration, a packet with what the chip has measured— and because `IPlatform` has to be able to name it.
#include "hal/lora.h"
// **And the GNSS, which also has its own vocabulary** (0.192.63): a sentence from the receiver, a satellite, the sky's date; and the same
// reason as the LoRa, that `IPlatform` has to be able to name it (docs/30, docs/50).
#include "hal/gps.h"
// **And the sound over the radio, which also has its own vocabulary** (0.200.75): a device in the air, a tone that is sent, and a state that is
// of a connection and not of a network (docs/30, docs/50).
#include "hal/a2dp.h"
// **And the camera, the web server and the mDNS** (1.1.0): three words of their own, so they live in headers of their own and here they are only
// included because `IPlatform` has to be able to name them (docs/47, docs/50).
#include "hal/camera.h"
#include "hal/notifications.h"
#include "hal/launcher.h"
// **And the accessibility service of the phone** (26/12/2026): the picture of its screen, through `takeScreenshot`.
#include "hal/accessibility.h"
// **And the clipboard of the phone** (26/12/2026): the words the person copied, which a long press on a box of text
// pastes at the caret (docs/50, docs/85).
#include "hal/clipboard.h"
#include "hal/microphone.h"
#include "hal/mdns.h"
#include "hal/web.h"

namespace hal {

enum Capability : uint32_t {
  kCapConsole = 1u << 0,
  // **Bit 1 was `ansi` and it is not used again** (0.190.187): the system stopped speaking escape codes, and a
  // capability that says the terminal speaks them invites writing them. The number stays free and the others do not move (docs/30, docs/50).
  kCapDisplay = 1u << 2,
  kCapInput = 1u << 3,
  kCapLed = 1u << 4,
  kCapLittlefs = 1u << 5,
  kCapSd = 1u << 6,
  kCapNvs = 1u << 7,
  kCapRtc = 1u << 8,
  kCapRtcWake = 1u << 9,
  kCapWifi = 1u << 10,
  kCapHttp = 1u << 11,
  kCapBattery = 1u << 12,
  kCapSleepLight = 1u << 13,
  kCapSleepDeep = 1u << 14,
  kCapProvisioning = 1u << 15,
  kCapImu = 1u << 16,
  // The air around the board: temperature and humidity, which is the SHT30 of the Paper and nothing
  // at all on the ATOMs (docs/50).
  kCapEnv = 1u << 17,
  // The glass: somebody can touch the board, and the kernel turns the fingers into taps, long
  // presses and drags (docs/30, docs/50).
  kCapTouch = 1u << 18,
  // **This glass washes itself whole on every boot** (0.192.10, the owner: *«that this model ALWAYS cleans the screen at boot
  // with splash hide (which cleans as much as it can)»*): a panel that keeps a ghost of whatever it was showing —the T5S3's ED047TC1 does, and the
  // picture of a sleep left on it is ink nobody wrote— gets `splash::hide()` at the boot, a `gc16` of the whole glass, **whatever
  // the reason of the boot is**: a power-on, a restart, a return from a sleep or an alarm with nobody in front. It is the board
  // that says it because it is the panel's behaviour and not a preference of a run (docs/50, docs/60).
  kCapWashAtBoot = 1u << 19,
  // **The LoRa radio** (0.192.49): a board with a SX1262 soldered to it and a driver that can put it to listen. It is a
  // capability and not an assumption because the module is optional on the board and because an app that shows a spectrum has to
  // be able to say «this board does not listen» instead of drawing a flat line that looks like empty air (docs/30, docs/50).
  kCapLora = 1u << 20,
  // **The GNSS receiver** (0.192.63): a board with a satellite module wired to a serial cable and a driver that can get the
  // position out of it. It is a capability and not an assumption for the same reason as the radio —the module is optional and the same board carries
  // two of the possible ones—, so a page that shows the sky has to be able to say «this board does not look at the sky» instead of
  // drawing an empty map that looks like a closed antenna (docs/30, docs/50).
  kCapGps = 1u << 21,
  // **The camera** (1.1.0): a board with a DVP sensor soldered on and a driver that can get a JPEG out of it. It is a capability and not an
  // assumption for the same reason as the GPS, and the day another board carries a camera nothing but its answer has to change
  // (docs/30, docs/47, docs/50).
  kCapCamera = 1u << 22,
  // **The notifications of the phone** (26/12/2026): a board that is a phone has them and the rest of the boards of this
  // project do not, so an app that reads them asks `sys.caps().notifications` before making a page that would be empty
  // on the T5S3 (docs/30, docs/50, docs/85).
  kCapNotifications = 1u << 23,
  // **The phone as a launcher** (26/12/2026): the board that is a phone can list its apps, start them and be its home
  // screen. Every other board of this project has none of that, so an app asks `sys.caps().launcher` first (docs/30,
  // docs/50, docs/85).
  kCapLauncher = 1u << 24,
  // **The accessibility service of the phone** (26/12/2026): the door Android opens to the screen of the whole device —
  // its picture and, later, its windows—. Only the board that is a phone has it (docs/30, docs/50, docs/85).
  kCapAccessibility = 1u << 25,
  // **The clipboard of the phone** (26/12/2026): the text a person copied in the phone, which a long press on a box of
  // text pastes at the caret. Only the board that is a phone has one, and with no clipboard a long press is the same
  // gesture it was (docs/30, docs/50, docs/85).
  kCapClipboard = 1u << 26,
  // **The microphone of the phone** (27/12/2026): only the board that is a phone records sound, which is what an app asks
  // before offering a key of it (docs/30, docs/50, docs/85).
  kCapMicrophone = 1u << 27
};

struct Caps {
  uint32_t bits = 0;

  bool has(Capability c) const { return (bits & static_cast<uint32_t>(c)) != 0; }
  void add(Capability c) { bits |= static_cast<uint32_t>(c); }
  // A board starts from `esp32_caps()` and takes away here the one its hardware really
  // lacks, with the reason written next to it (docs/50).
  void remove(Capability c) { bits &= ~static_cast<uint32_t>(c); }
};

// Capability table, indexed by position. Used by the shell and by sys.caps().
uint32_t cap_count();
const char* cap_name(uint32_t index);
uint32_t cap_bit(uint32_t index);

// Why the board came back. `kPowerOn` is a plain boot, `kTimer` is the chip's own sleep
// timer, `kConsole` a byte on the serial port, `kOther` anything else, and `kClock` is the
// **clock chip's alarm**: a board that was powered off and that a quartz brought back, which
// is not the same thing as a timer and is the strongest evidence of a good wake (docs/60).
// **What has woken the board, and the finger is a thing apart from the button** (0.190.19): a deep sleep of this system has three doors —the hour, a
// key and, if a person asked for it, the glass— and the board knows which one it was: the chip's `ext0` is the key of the dial and its
// `ext1` is the line of the touch controller. A single `kOther` for both was a log line that said «a button» when it had been
// a finger (docs/50, docs/60).
enum class WakeCause : uint8_t { kPowerOn = 0, kTimer = 1, kConsole = 2, kOther = 3, kClock = 4, kTouch = 5 };

enum class OpenMode : uint8_t { kRead = 0, kWrite = 1, kAppend = 2, kReadWrite = 3 };

enum class NodeType : uint8_t { kNone = 0, kFile = 1, kDir = 2 };

struct Stat {
  NodeType type = NodeType::kNone;
  uint32_t size = 0;
  int64_t mtime = 0;  // epoch seconds, 0 when the backend does not know
};

struct ListEntry {
  const char* name = nullptr;  // owned by the backend during the call only
  NodeType type = NodeType::kNone;
  uint32_t size = 0;
  int64_t mtime = 0;
};

class ListSink {
 public:
  virtual ~ListSink() {}
  // Return false to stop the listing early.
  virtual bool on_entry(const ListEntry& entry) = 0;
};

// Space the VFS pool lends to a backend for one open file. Fixed size on
// purpose: opening a file must never allocate.
struct FileSlot {
  uint32_t size = 0;
  void* impl = nullptr;
};

class IClock {
 public:
  virtual ~IClock() {}
  virtual int64_t epoch_ms() = 0;
  virtual bool set_epoch_ms(int64_t epoch_ms) = 0;
  virtual int64_t monotonic_ms() = 0;
  // Only one wake is ever armed: the nearest deadline. See docs/60.
  virtual bool arm_wake(int64_t at_epoch_ms) = 0;
  virtual void disarm_wake() = 0;
  virtual WakeCause last_wake() = 0;
  virtual bool can_wake() const = 0;
  // **Who has kept the wake** (0.189.149): on the last `arm_wake` went —`"chip"` is the battery-backed clock of the
  // board (the Paper's BM8563, whose alarm is wired to the power circuit and whose quartz counts the wait), `"timer"` is
  // the SoC's own RTC timer, and `"none"` is nothing armed—. A board with both keeps the deadline in one of them and never
  // in the two (docs/50, docs/60), that is, «an armed alarm» without saying where it is is a line that explains nothing, which is what
  // the owner asked to see in the log.
  virtual const char* wake_keeper() const { return "none"; }
  // Takes the hour back from wherever this board keeps it properly. A board whose hour is a
  // chip with a battery behind it answers by reading it; one whose hour is the chip's own
  // counter has nothing to take and does nothing. The system asks after every sleep that came
  // back, because a sleep is exactly when its own counter drifts (docs/60).
  virtual void resync() {}
  // Where the epoch comes from: "rtc" when a battery-backed chip keeps it,
  // "soc" when it is the SoC's own counter, "none" when nobody has set it yet
  // and the epoch is 0. docs/60 is the rule; time.caps() repeats it to apps.
  virtual const char* source() const = 0;
  // **Which clock it is, and whether it can carry it** (0.190.153, the owner: *«Add the information to the Battery app»*). `chip_name()` is the
  // model of the battery-backed chip that this board has at its edge —**the name is given by the board and not by the driver**, because the same code
  // talks to a PCF8563 and to a BM8563 and they are different chips with the same registers— and it is empty where there is none.
  // `chip_state()` is what that chip says of itself: `"none"` that the board does not have it, `"silent"` that it does not answer or that
  // what answers is not a time, `"lost"` that its battery left it (the VL bit) and `"ok"` that it really keeps it. An app
  // that lives on an alarm wants to know it: a sample that depends on a clock without a battery only arrives while the board is on
  // (docs/30, docs/50, docs/60).
  virtual const char* chip_name() const { return ""; }
  virtual const char* chip_state() const { return "none"; }
};

class IStorage {
 public:
  virtual ~IStorage() {}
  virtual bool stat(const char* rel, Stat& out) = 0;
  virtual bool list(const char* rel, ListSink& sink) = 0;
  virtual bool open(const char* rel, OpenMode mode, FileSlot& slot) = 0;
  virtual int32_t read(FileSlot& slot, void* buf, uint32_t len) = 0;
  virtual int32_t write(FileSlot& slot, const void* buf, uint32_t len) = 0;
  virtual bool seek(FileSlot& slot, uint32_t pos) = 0;
  virtual bool close(FileSlot& slot) = 0;
  virtual bool remove(const char* rel) = 0;
  virtual bool mkdir(const char* rel) = 0;
  virtual bool rename(const char* from, const char* to) = 0;
  virtual bool space(uint64_t& total, uint64_t& free) = 0;
  // **What the volume has half done, finished** (0.189.18, the owner: *«Will it have had time to write it all to the SD?? it has powered off
  // all very fast. Do a flush on every device you can before starting the shutdown process»*): every file of
  // this system is opened, written and closed inside one call —`write_block` is the only writer of a session— so the
  // medium has the bytes by the time `close` answers, and what this door adds is the half a backend may still be keeping
  // in its own buffers. **A backend that has nothing pending answers true and says so in its own comment** instead of
  // pretending it did something; what the caller does with it is log the answer and then let the board rest (docs/70,
  // docs/75).
  virtual bool flush() { return true; }
  // **Empty the volume** (0.171.0, docs/70, docs/90): every file and every folder of its root goes and the volume
  // stays mounted with the format it has — the card is FAT before and after, and what a person gets is an empty card—.
  // It is what the page of the eraser means by formatting, and `removed` says how many files went so the page can
  // report it. **A backend that cannot do it says so instead of pretending**: the default answers false and the kernel
  // turns that into `E_UNSUPPORTED`, which is the difference between "there is nothing to erase" and "not here"
  // (docs/30).
  virtual bool format(uint32_t& removed) {
    removed = 0;
    return false;
  }
};

class IKeyValue {
 public:
  virtual ~IKeyValue() {}
  // `cap` is how much room the caller has and `len` comes back with what was
  // read: two numbers and not one, because the one-number version asked the
  // caller to put the capacity in `len` before the call, and a caller that wrote
  // `size_t len = 0;` read nothing and was never told (measured on the board,
  // 31/10: the network was saved and `network:` kept saying none).
  virtual bool get(const char* ns, const char* key, void* buf, size_t cap, size_t& len) = 0;
  virtual bool set(const char* ns, const char* key, const void* buf, size_t len) = 0;
  virtual bool erase(const char* ns, const char* key) = 0;
  // Iteration: pass first = true for the first key of the namespace.
  virtual bool next(const char* ns, const char*& key, bool& first) = 0;
  // The namespaces themselves, for the /nvs mount to list them as directories
  // (docs/70). Same convention: first = true starts again.
  virtual bool next_namespace(const char*& ns, bool& first) = 0;
  // **What the store has half done, finished** (0.189.18): the board's `set` commits its namespace when it closes
  // it, and a backend that keeps its write in a buffer of its own says here that it has written it. What the caller does
  // with the answer is say it in the log before the current is cut (docs/75).
  virtual bool commit() { return true; }
  // How full the store is, in **entries**: the NVS is not bytes, it holds a fixed number
  // of entries and a store with none left refuses the next save. `used` of `total` is the
  // number that says whether the next alarm fits; `total` is 0 when the backend has no
  // ceiling to report, which is the emulator's case (docs/70).
  virtual bool stats(uint32_t& used, uint32_t& total) = 0;
};

// How the network is, as the kernel keeps asking. A board never blocks on the
// radio: it starts and then says in which of these it is (docs/30, docs/50).
enum class NetState : uint8_t { kOff = 0, kConnecting = 1, kUp = 2, kFailed = 3 };

// Provisioning: the board opens its own access point, somebody hands it the
// network (the Espressif app, over protocomm) and then it is done. It is the
// board that keeps the credentials, in its own store, so that `net.provision`
// is only about the act of handing them over (docs/50).
enum class ProvState : uint8_t { kOff = 0, kRunning = 1, kDone = 2, kFailed = 3 };

// How a person hands the network to the board. Bluetooth is the way the maker of
// the chip recommends and it does not take the phone off its own network; the
// access point is kept because it needs no Bluetooth at all, and a board that
// cannot open one is a board that cannot be provisioned (docs/50).
enum class ProvTransport : uint8_t { kSoftAp = 0, kBle = 1 };

// **Who asks, said with its name** (1.0.10): the tile server of the OpenStreetMap refuses —and it is right to— a client that
// does not carry a name of its own, and every page of this system has to say the same one, on the board and on the PC (docs/40,
// docs/50). It is a constant and not a setting: the name of the thing that asks is not a preference of the person using it.
const char* const kWhoAsks = "lunokOS (ESP32; +https://github.com/lunokjod/lunokOS)";

// What a download is allowed to cost. There is no header list: nothing has asked
// for one and a list of headers costs memory that docs/75 has not given away.
struct HttpOpts {
  uint32_t timeout_ms = 10000;
  // How many bytes of the page the caller wants in memory. **Zero is a page that is only wanted on a
  // volume**, and then `sink` has to be there (docs/30).
  uint32_t max_bytes = 16384;
  // **A page too big for memory goes to a file instead of being refused**: with a sink and a path
  // inside that unit, the body that grows past `max_bytes` is written there —the first `max_bytes`
  // included— and the whole page can be worked with once it is down. A page that fits never touches
  // the volume. `nullptr` is a page that only lives in memory (docs/30, docs/75).
  IStorage* sink = nullptr;
  const char* sink_path = nullptr;
  // **The method, which until now was always GET** (0.199.3): a POST **without a body** and that is it, which is what all the orders
  // of a media server are and what a command needs (docs/30, docs/50). **And since 26/12/2026 a POST carries a body and the
  // headers it needs**, which is what an API of a language model asks for —a JSON and an `Authorization`— and what no door of
  // this system could send before (docs/30, docs/50, docs/85).
  bool post = false;
  // **What the POST carries**: the bytes of the body and the headers, `name` and `value` in two lists of the same length.
  // They belong to whoever calls and are read while the call lasts: the board copies them into its own work.
  const char* post_body = nullptr;
  uint32_t post_len = 0;
  const char* const* header_names = nullptr;
  const char* const* header_values = nullptr;
  uint8_t header_count = 0;
  // **The certificate with which it has to talk, if whoever asks has it** (1.1.7, docs/47): a server with a self-signed certificate —the
  // camera of this system— is not under any authority and the bundle of the build refuses it, which is what it has to do. What it can
  // do is say which certificate is expected: the client verifies the session **against this PEM and against no other**, that is,
  // the encryption stops being a promise and the name of the server does not even need to be checked. `nullptr` is the usual path, with the
  // authorities of the build (docs/30, docs/50).
  const char* cert_pem = nullptr;
  // **Or no check of the certificate, and then what is left is the encryption** (1.2.5): the camera of this system has a self-signed
  // certificate that no authority backs, and the client cannot validate its origin. `insecure` says that what the server
  // gives is accepted —**the connection stays encrypted**, the key and the photo do not travel in the clear— and what is lost is knowing that the server is who
  // it says it is. `cert_pem` is the opposite: the certificate that is expected, and then the session is verified against it. If both are
  // there, `cert_pem` commands (docs/30, docs/47).
  bool insecure = false;
};

// Why a page did not arrive, said as a cause and not as a word: the code an app
// reads (E_HTTP, E_TLS, E_TOOBIG) is the kernel's to choose (docs/30).
enum class HttpError : uint8_t {
  kNone = 0,
  kConnect,   // the server was not reachable, or it stopped talking
  kTls,       // the certificate was not accepted, or the handshake failed
  kTooBig,    // more bytes than the caller allowed
  kNoMemory,  // no room for the page in what is left of the heap
  kStorage,   // the volume refused the page: no room, or a write that did not go in
  kStopped    // nobody wants the answer any more (docs/75)
};

struct HttpResult {
  int status = 0;        // the HTTP status, 0 when there was no answer
  char* body = nullptr;  // owned by the board until http_release
  // In memory, or **in the file** when `saved`: the size the page has, which is what the caller wants
  // to hear whether it went to the heap or to a volume (docs/30).
  uint32_t body_len = 0;
  // True when the page is in the sink and not here: `body` is null and `body_len` is the size of the
  // file that was written, the whole page from its first byte (docs/30).
  bool saved = false;
  HttpError error = HttpError::kNone;
  // **The words of the board for a page that has not arrived** (0.200.62): `E_IO` means «the volume has
  // refused the page» and does not say if it was that it did not fit, that it could not be opened or that it was left half
  // written. The driver knows it —it has the number of bytes of the page and the ones left in the volume— and this field
  // is what makes the app able to say it to the person instead of guessing it (docs/30, docs/70, docs/75).
  char note[128] = {0};
};

class INet {
 public:
  virtual ~INet() {}
  // Starts connecting and returns at once. There is no timeout here on purpose:
  // the deadline belongs to the kernel, which is the one that must keep turning
  // while the radio works (docs/30).
  virtual bool wifi_start(const char* ssid, const char* pass) = 0;
  // Connects with the network the board already has stored. This is what makes
  // provisioning worth anything after a reboot (docs/50).
  virtual bool wifi_start_stored() = 0;
  // Puts a network in the board's own store, so that it is there after a reboot
  // and so that `net.connect_stored` can use it. It does not connect.
  virtual bool wifi_store(const char* ssid, const char* pass) = 0;
  // Which network the board has stored, so an app can say it out loud.
  virtual bool wifi_stored_ssid(char* out, size_t cap) = 0;
  // **The whole pair and not only the name** (0.200.48): when a phone provisions the board the credentials go to the driver and
  // not to us, that is, this is the only door that can read the key and put it in the list of the system. It has a default definition
  // because a band that does not know how to answer it does not have to change anything: what cannot be read stays where it was
  // (docs/50).
  virtual bool wifi_stored_pair(char* ssid, size_t ssid_cap, char* pass, size_t pass_cap) {
    (void)ssid;
    (void)ssid_cap;
    (void)pass;
    (void)pass_cap;
    return false;
  }
  virtual NetState wifi_state() = 0;
  virtual bool wifi_disconnect() = 0;

  // **The wifi radio, really on and off** (0.190.221, the owner: *«for now these buttons are to turn radios off and on»*): until
  // now this band only knew how to **connect** —`wifi_start` turns the radio on and binds to it—, and a person who wanted the radio on without a
  // network had no door. Turning on means the driver up and the station started; turning off means the driver stopped, and the next
  // turning on starts it again without installing it again (docs/50).
  //
  // **And they have a default definition** like the rest of the HAL: a band that knows nothing of it answers no, and the switch of the card
  // is not painted because `net::available()` already says it before (docs/45).
  virtual bool wifi_radio_on() { return false; }
  virtual bool wifi_radio_off() { return false; }
  virtual bool wifi_radio_is_on() const { return false; }

  // **The address that the network has given it** (1.1.0, docs/47): a board connected to a WiFi does not know it before the DHCP tells it, and an
  // app that has to publish where it is —a camera that someone else has to go and find— needs it in text, `192.168.1.42`. False when there
  // is no network (docs/50).
  virtual bool wifi_ip(char* out, size_t cap) {
    (void)out;
    (void)cap;
    return false;
  }
  // The signal of the network it is on, in dBm. Zero means that there is none, and zero is not a number that a page can show as if
  // it were a measurement (docs/30, docs/47).
  virtual int32_t wifi_rssi() const { return 0; }

  // Scanning the networks around, without waiting for the radio: start it, ask
  // whether it is done in every turn, and then how many it found (docs/50).
  virtual bool wifi_scan_start() = 0;
  // **Why the last thing asked of the radio was refused**, in the driver's own words when it has them
  // (0.118.10). `E_BUSY` is the right answer for a radio that is working on something else, and the
  // wrong one for a radio that never came up —no memory for it, a driver that would not start, a scan
  // the chip turned down—: they are different faults with different fixes and the board answered the
  // same four letters to all of them (the ATOM, 8/11) (docs/30, docs/50).
  virtual const char* last_error() const { return ""; }
  // **Why the last association went down**, in the number of the driver (0.197.0): `15` is a password that is not and `201` an access point
  // that is not there, and the difference is what decides whether it is worth trying again —three times with a bad password are three
  // times the same answer— (docs/30, docs/50). Zero means that the radio knows nothing of it.
  virtual int32_t wifi_last_reason() const { return 0; }
  // **If what refused the radio was memory** (0.200.70): the same question the Bluetooth answers, for the same reason —
  // `ESP_ERR_NO_MEM` from `esp_wifi_init` is a board that has to start again, and any other code is a radio with a fault— (docs/50).
  virtual bool last_refusal_was_memory() const { return false; }
  virtual bool wifi_scan_done() = 0;
  virtual uint32_t wifi_scan_count() = 0;
  // One entry of the last finished scan: its name and its signal. True when the
  // index is there.
  virtual bool wifi_scan_record(uint32_t index, char* ssid, size_t cap, int32_t& rssi) = 0;

  // Provisioning, again without waiting: start the access point and the
  // protocomm service, and ask how it is going in every turn. `pop` may be
  // nullptr when the board has no way to show one (docs/50).
  // `service_name` comes in empty and the board fills it: the name a phone has to
  // look for is the one the radio announces, and only the board knows its MAC. The
  // caller prints the QR with what comes back (docs/50).
  virtual bool prov_start(const char* pop, char* service_name, size_t cap,
                          ProvTransport transport) = 0;
  // Time from a server on the network: start and return, and the kernel asks
  // `ntp_synced` in every turn. `epoch_ms` comes back with the time the server
  // gave, and the kernel puts it in the clock, so both bands set the clock the
  // same way (docs/60).
  virtual bool ntp_start(const char* server) = 0;
  virtual bool ntp_synced(int64_t& epoch_ms) = 0;

  virtual ProvState prov_state() = 0;
  virtual bool prov_stop() = 0;
  // True when the board already knows a network: provisioned once, or given one
  // by hand. There is nothing to provision in that case.
  virtual bool prov_provisioned() = 0;
  // Forgets the stored network, so the next boot is a board with no network at
  // all (docs/50).
  virtual bool prov_forget() = 0;
  // A page, downloaded in a task of the board's own so that nothing here blocks:
  // the kernel starts it and asks `http_poll` in every turn (docs/30). The answer
  // is 0 when there is nothing to start, and then nothing will be answered.
  virtual uint32_t http_get_start(const char* url, const HttpOpts& opts) = 0;
  // False when the operation is not one of this board's. `done` says whether the
  // answer is ready; `out` is only read when it is.
  virtual bool http_poll(uint32_t op, bool& done, HttpResult& out) = 0;
  // Frees what the request left behind, and it must be called once whatever the
  // outcome was: a caller that forgets it leaves a page in the heap. On a request
  // that is still running it means "nobody wants the answer", and the task drops
  // it (docs/75).
  virtual void http_release(uint32_t op) = 0;
};

// **The Bluetooth, which in this system is a keyboard** (0.190.179, the owner: *«add bluetooth to the project, let's do an experiment»*).
// The radio of an ESP32 can be a keyboard for a phone or a computer, and that is the one use this system has for it: it is not a
// network —there is nothing to connect to— and it is not a device of its own —it has no page, no session and nothing to store—, that
// is, what there is is a door: **writing characters to another device**. The letters are there by HID Usage ID (`0x04` is
// the `a`, `0x28` the return), which is what the keyboard of any system understands (docs/30, docs/50).
//
// **And the radio commands over sleep**: a light sleep stops the clocks that a live link needs, that is, while this is on the chip does not
// nap (`wants_the_chip_awake`). It is the price of being a keyboard and it is said, instead of leaving a connection that falls by itself (docs/50, docs/60).
class IBluetooth {
 public:
  virtual ~IBluetooth() {}
  // If this board has the radio and the build carries it inside. A board that says no does not have to receive any call and the system says so.
  virtual bool can_bluetooth() const { return false; }
  // **Turning the keyboard on with the name the other device will see**, and turning it off. Turning it on twice is not an error.
  virtual bool keyboard_start(const char* name) {
    (void)name;
    return false;
  }
  virtual void keyboard_stop() {}
  // If someone is connected: a keyboard that does not say it sends characters into the void.
  virtual bool keyboard_connected() const { return false; }
  // **The address of this board, the one of the radio** (0.200.11): the six bytes that the eFuse carries and the name is made of, and what makes
  // the serial beacon be of this board and not of a generic one. It can be asked before the stack has synchronised. False
  // in a board that does not have it (docs/50).
  virtual bool address(uint8_t out[6]) const {
    (void)out;
    return false;
  }
  // **If this radio can go with the keyboard and a beacon at the same time** (0.200.11, the owner: *«Why can't bt dev beacon coexist with the
  // keyboard?»*): with a legacy advertisement it cannot —a single content, and an iBeacon has to be non-connectable— and with the multiple advertisement
  // sets of BLE 5 it can. The kernel asks it before turning on the serial beacon, because in a board that cannot the serial beacon
  // would be the board without a keyboard (docs/50).
  virtual bool beacon_can_live_with_the_keyboard() const { return false; }
  // **The name with which this board announces itself**: its own, with the last two bytes of the radio address (`lunokOS-A1B2`), so that two
  // boards nearby are not twice the same name (0.190.197).
  virtual const char* device_name() const { return "lunokOS"; }
  // A key pressed and released, with the HID modifiers (`0x02` is Shift). It returns false if there is nobody at the other end.
  virtual bool keyboard_tap(uint8_t mods, uint8_t usage) {
    (void)mods;
    (void)usage;
    return false;
  }
  // **If the radio wants the chip awake**: true while the keyboard is on, that is, the turn does not open the lock of the nap.
  virtual bool wants_the_chip_awake() const { return false; }

  // ---- the iBeacon (0.194.0) ----
  //
  // **The same advertisement with another content** (the owner: *«can you integrate this (iBeacon) into ble dev? `ble dev beacon on`»*, with the
  // Mynewt tutorial at hand): a beacon does not want a link and does not carry a report map — it *is* four numbers said into the air
  // (a proximity UUID, a major, a minor and the power it is expected to give at one metre) so a phone can place it. **A legacy
  // advertisement is one payload and not two**, that is, while the beacon is on the device side announces that and not the keyboard,
  // and the keyboard is off but not forgotten: `beacon_stop()` puts it back (docs/50).
  //
  // The format is Apple's and the stack of the IDF puts it: `ble_ibeacon_set_adv_data` of NimBLE makes the twenty-five bytes of manufacturer
  // data (`4C 00`, `02 15`, the UUID, the major and the minor in big-endian, and the calibrated signal) and the flags, which is the whole
  // Mynewt tutorial (docs/50).
  struct Beacon {
    uint8_t uuid[16];  // the proximity UUID, in the order the air carries it
    uint16_t major;
    uint16_t minor;
    int8_t power;  // the RSSI this beacon is expected to give at one metre, in dBm
  };
  virtual bool beacon_start(const Beacon& beacon) {
    (void)beacon;
    return false;
  }
  // ---- the battery and the console, over BLE (0.196.0) ----
  //
  // **Two services of the GATT table that can be opened and closed** (the owner: *«Add to bt dev battery on/off to notify the battery»*
  // and *«bt dev console on/off to expose the system shell (the same that is seen via serial, but over ble)»*): the battery one is the
  // **Battery Service** of Bluetooth (0x180F) with the level at 0x2A19, which is what a phone or a watch already knows how to read; the console
  // one is the **Nordic UART Service** —two characteristics, one to write to it and one to receive notifications from it—, which is what
  // the BLE terminal apps that exist for phones speak (docs/50).
  //
  // **Closed means that they do not answer**: the services are in the table from the first pair and `on` is what makes them answer, that
  // is, a write to the console port with the switch off is refused and does not reach anyone's shell (docs/30,
  // docs/50).
  typedef void (*ConsoleSink)(const uint8_t* data, uint16_t len);
  virtual bool battery_on() { return false; }
  virtual void battery_off() {}
  virtual bool battery_is_on() const { return false; }
  // **Why the last thing asked of the radio could not be done** (0.200.63): `battery_on` and `console_on` return false and
  // the page could only say «it has not gone up», which is the name of the symptom and not the reason. The driver knows if what has failed is the
  // stack (and with how many free bytes), the service of the keyboard or the controller, and that is what it answers here; a radio that has nothing
  // to say answers the empty string and then the page says the code and that is it (docs/30, docs/50, docs/75).
  virtual const char* last_error() const { return ""; }
  // **If what refused the radio was memory and not the hardware** (0.200.70): a board that has no room for the radio and a
  // radio with a fault say the same sentence from outside —`the radio did not come up`—, and they want opposite things: the first one
  // is a system that has to start again with its heap empty and try once more, and the second one is a board without a radio. The
  // driver is the only one that knows which of the two it was, so it says it here (docs/50, docs/75).
  virtual bool last_refusal_was_memory() const { return false; }
  // **The level, when it changes**: false means that there is nobody listening or that the service is closed, and neither of the two things is an error.
  virtual bool battery_level(uint8_t percent) {
    (void)percent;
    return false;
  }
  // **Where what is written through the console port arrives**, and what is sent from it: the radio does not know what a command is, it only receives bytes and
  // gives them to the system, which is the one that has the shell (docs/30, docs/50).
  virtual void console_sink(ConsoleSink sink) { (void)sink; }
  virtual bool console_on() { return false; }
  virtual void console_off() {}
  virtual bool console_is_on() const { return false; }
  virtual bool console_send(const uint8_t* data, uint16_t len) {
    (void)data;
    (void)len;
    return false;
  }
  // Turning it off: if the device side was on, the keyboard and the mouse announce themselves again.
  virtual void beacon_stop() {}
  virtual bool beacon_on() const { return false; }

  // ---- the host side (0.190.188) ----
  //
  // **The same radio, the other direction**: `bt scan` looks at who is there, `bt pair` keeps one and what the keyboard writes arrives at the
  // system as if it came from the cable. The board is the **host** here and the keyboard is somebody else's, that is, the three
  // questions are the three of a connection: who is there, who we have bound to, and if the binding is still there (docs/30, docs/50).
  //
  // **The radio commands over sleep the same as in the device**: a link that sleeps is not a link, and the lock of the turn already asks
  // `wants_the_chip_awake` for both sides.
  virtual bool can_host() const { return false; }
  // **The radio for the host, without being a keyboard** (0.190.192): `bt host on` turns the stack on and that is it; `off` closes the link and, if the
  // device of this board is also off, brings the whole radio down. Without this, the host only came on when someone scanned, and
  // the state did not say whose radio it was (docs/50).
  virtual bool host_on() { return false; }
  virtual void host_off() {}
  // **If the host side has been asked for**: the radio can be turned on by the device and that does not mean that anyone is listening. It is what makes
  // `bt` able to say `off` when both sides are, and `on` when one of the two lives (docs/30, docs/50).
  virtual bool host_is_up() const { return false; }
  // A device that has answered the scan, with **everything** the advertisement carries (0.190.196, the owner: *«I don't believe it does not fish a single
  // name! nor identify the type, nor any additional info (battery signal… I don't know some more data)»*): the signal it came with, the appearance
  // the maker declared and the first service it announced, which is what allows saying what it is when it does not say how it is called (docs/50).
  struct Peer {
    uint8_t addr[6];
    uint8_t addr_type;
    uint8_t name[24];  // empty if the advertisement did not carry one
    bool hid;          // announces the service 0x1812
    int8_t rssi;       // the signal, in dBm: closer to zero is closer
    uint16_t appearance;  // 0 if it declares none
    uint16_t service;     // the first sixteen-bit service it announces, 0 if it announces none
  };
  // **Scan and wait**: it fills `out` and returns how many there are. It blocks whoever asks (a few seconds), that is, the prompt says so
  // before doing it; nothing of the turn depends on this (docs/30).
  virtual uint8_t host_scan(uint32_t ms, Peer* out, uint8_t cap) {
    (void)ms;
    (void)out;
    (void)cap;
    return 0;
  }
  // Bind to one of the devices of the last scan, by index. It returns false if the device is not there or if the radio cannot.
  virtual bool host_pair(uint8_t index) {
    (void)index;
    return false;
  }
  // If there is someone bound and writing.
  virtual bool host_connected() const { return false; }
  // **If this board has ever paired anything** (0.190.203): asking it to the store of the radio wants the stack up, and starting the stack
  // of a blank board only so that it tells you there is nothing —with the calibration of the PHY that goes behind it the first time— is what
  // this question saves. A radio that does not know it says yes: the default is the old behaviour, and being wrong towards
  // «try it» breaks nothing (docs/50, docs/60).
  // **If the other end has turned the reports on** (0.190.208): a device connects and right away writes the CCCD of each input
  // characteristic it wants to receive, and until it does a notification arrives nowhere. It is the difference between «connected» and «connected and
  // listening», and a page that knows it can say it instead of leaving a person pressing keys into the void (docs/50).
  //
  // **And since 0.191.0 one of them can be asked** (the owner: *«and can't we announce the two devices always? afterwards whether there is
  // a keyboard or mouse app is indifferent»*): the board always publishes the keyboard and the mouse, that is, the other end can turn one of them on
  // and not the other —and a page that moves a pointer wants to know about the mouse, not about the pair—. `reports_enabled()` is the «any», which is the
  // that a person wants to know at a glance (docs/50, docs/30).
  // **Forgetting the other end** (0.191.2): a host keeps **the report map it read when it paired** and never reads it again, that
  // is, a map that has changed —like the one of this board, which went from three maps to one— leaves a bond that parses the reports
  // with the old map. What the board can do is forget the bond on its side and close the link, so that the other end has to
  // pair again; **what it cannot do is erase the memory of the other one**: there what is needed is to take the device off the list (docs/50).
  virtual void device_forget() {}

  enum class Report : uint8_t { kKeyboard = 0, kMouse = 1 };
  virtual bool report_enabled(Report which) const {
    (void)which;
    return false;
  }
  virtual bool reports_enabled() const { return false; }

  virtual bool host_remembers() const { return true; }
  // **Coming back with the keyboard that was already there** (0.190.191): the bonds are in the store, so the board can go back to the keyboard it was
  // paired with without a person scanning anything. It throws the link and returns; what arrives after is already said by `host_connected` (docs/50).
  virtual bool host_reconnect() { return false; }
  // **The five lights of the virtual keyboard**, as the other device left them (0.190.191). Zero in a board without a radio.
  virtual uint8_t keyboard_leds() const { return 0; }

  // ---- what this board is, not what it listens to (0.190.193, and always both things since 0.191.0) ----
  //
  // **The keyboard and the mouse, always and at the same time** (0.191.0, the owner: *«and can't we announce the two devices always? afterwards whether there is a
  // keyboard or mouse app is indifferent»*): there had been three modes —keyboard, mouse and both— and the mode was a decision that
  // the host paid for, because a new map does not fit in an old bond (a phone reads the map when it pairs and never reads it again).
  // With a single map, with **report IDs** (the keyboard 1 and the mouse 2), there is nothing to change and nothing to erase: what an
  // app does with the board is a matter of the app and not of the advertisement (docs/50). **The price is the boot protocol**, which a device with report IDs
  // cannot serve; whoever wanted it wanted only the keyboard of a PC before the operating system (docs/50).
  // A relative movement, and the report goes back to zero at once so that the cursor does not run away.
  virtual bool mouse_move(int8_t dx, int8_t dy) {
    (void)dx;
    (void)dy;
    return false;
  }
  // The buttons that stay pressed: bit 0 left, 1 right, 2 middle.
  virtual bool mouse_press(uint8_t buttons) {
    (void)buttons;
    return false;
  }
  virtual uint8_t mouse_buttons() const { return 0; }
  // A whole click: it is pressed, a moment is waited and it is released.
  virtual bool mouse_click(uint8_t buttons) {
    (void)buttons;
    return false;
  }
  // **Undoing the binding**: what the keyboard has stored at the other end also has to be erasable, or a device that is no longer there
  // stays bound forever (docs/50).
  virtual void host_forget() {}
  // **Where the keys go**: the radio does not know what a character is, it only receives the bytes of a HID report and gives them to the system with its own
  // size —eight for a keyboard, three or four for a mouse—. What turns them into text is the kernel, which is the one that knows about keys (docs/30, docs/50).
  typedef void (*HostSink)(const uint8_t* report, uint8_t len);
  virtual void host_sink(HostSink sink) { (void)sink; }
};

// How deep the sleep is (docs/90, M6). `kLight` keeps the memory, the interpreter
// and the console: the system goes on where it was. `kDeep` keeps only what the
// RTC holds: the board restarts and boots again, and what was running comes back
// from the session record (docs/30).
enum class SleepMode : uint8_t { kLight = 0, kDeep = 1 };

// **Why the chip has restarted, which is a thing only it knows** (0.190.68, the owner: *«remember that the esp32 has states at boot, so
// the firmware will know if it has woken up normally or from a deep sleep»*). The ESP32 answers `esp_reset_reason()` and what comes out of it is not debatable:
// power-on, deep sleep, a software restart, a panic, a drop in voltage. It is what makes a board know if the boot is
// the first one or a return, and what no saved mark can know for sure —a mark can be lost, and a board that has been left without
// current just after writing it would say it has slept when what has happened is that it has been unplugged— (docs/50, docs/60).
enum class ResetCause : uint8_t {
  kPowerOn = 0,    // the current has come back: the first switch-on, or the battery put in
  kDeepSleep = 1,  // the chip has woken from a deep sleep (ESP_RST_DEEPSLEEP)
  kSoftware = 2,   // a restart asked for by the system (ESP_RST_SW)
  kPanic = 3,      // the exception, the dog or the watchdog of the chip (ESP_RST_PANIC and company)
  kBrownout = 4,   // the voltage has fallen below what the chip wants (ESP_RST_BROWNOUT)
  kExternal = 5,   // the reset pin (ESP_RST_EXT)
};

// **The name of the cause, in one word**, which is what a line of the log can say.
inline const char* reset_cause_word(ResetCause cause) {
  switch (cause) {
    case ResetCause::kDeepSleep:
      return "a deep sleep";
    case ResetCause::kSoftware:
      return "a restart of the system";
    case ResetCause::kPanic:
      return "a panic";
    case ResetCause::kBrownout:
      return "a brownout";
    case ResetCause::kExternal:
      return "the reset pin";
    default:
      return "the power coming back";
  }
}

class IPower {
 public:
  virtual ~IPower() {}
  // The battery, when the board can tell. False is "this board has no gauge", not
  // "empty": the ATOM is powered by its cable and says it cannot tell (docs/50).
  virtual bool battery(int& mv, int& pct, bool& charging) = 0;
  // **If there is a cable inside, which is not the same as being charging** (0.192.12, the owner: *«And why is the usb icon not seen when it is
  // plugged in?»*): `charging` is a cell that is filling —the BQ25896's `CHRG_STAT` in pre-charge or fast—, and a board with a full cell on
  // its cable says `done` and answers **no** there; the cable, though, is in. The mark of the port of the bar is «there is a cable»
  // (a feeding one or one an app has taken), so it asks this and not the other, and a board that cannot tell answers false and keeps the
  // figure of the bolt as its only word about the charge (docs/30, docs/50, docs/85).
  virtual bool on_a_cable() const { return false; }
  // **What a charge indicator knows and a divider on an ADC does not** (0.190.155, the owner: *«Look at the battery examples (is that the hardware
  // we have?) ... If they serve us, add the information to the battery app»*). The T5 E-Paper S3 Pro carries a **BQ27220** that
  // counts coulombs —the maker's own example reads its current, its capacities and its health—, and a board with a divider only has
  // two numbers. `kUnknown` is «this part does not say» and is not zero: zero mA is a board doing nothing and not a board that
  // cannot measure. The defaults answer false, that is, a board without an indicator pays nothing (docs/30, docs/50, docs/60).
  static const int kUnknown = -32768;
  struct BatteryDetail {
    int current_ma = kUnknown;   // negative while the cell feeds the board
    int full_mah = kUnknown;     // what the cell holds now that it is older
    int left_mah = kUnknown;
    int design_mah = kUnknown;   // what it was sold as
    int temp_c10 = kUnknown;     // tenths of a degree Celsius, the cell's own sensor
    int health = kUnknown;       // percent of the design capacity the gauge still trusts
    int cycles = kUnknown;       // charge cycles it has counted
    // **And what the gauge says of full** (0.192.16, the owner: *«why if the batt is at 38% is it not charging?»*): `FC` is the gauge's own
    // «full-charged is detected» —the bit it puts up when the charge current has tapered at the top of the cell— and `TCA` its terminate-charge
    // alarm. It is not the percentage and it is not the charger: it is what the counter thinks of the cell, and without it a 38 % with 4159 mV cannot be
    // undone (docs/50, docs/95).
    bool declared_full = false;
    bool terminate_alarm = false;
  };
  virtual bool battery_detail(BatteryDetail& out) {
    (void)out;
    return false;
  }

  // **The charger, which is the other chip of the battery** (0.190.156, the owner: *«We have the PMU very abandoned ... Look for which model
  // we have on the T5S3 Pro and implement it»*). The T5 E-Paper S3 Pro carries a **BQ25896** at 0x6B —the maker's README says so and its
  // own driver reads these same registers— and what it adds to the gauge is the other half of the picture: whether a cable is in,
  // what it is (a host or an adapter), how much current is going **into** the cell, the voltage of the input and the system rail.
  // A board without one answers false and the page says nothing about a charger it does not have (docs/30, docs/50, docs/60).
  struct ChargerDetail {
    int vbus_mv = kUnknown;    // 0 with no cable, and the value of the supply with one
    int ichgr_ma = kUnknown;   // what is going into the cell, and nothing while it is not charging
    int vsys_mv = kUnknown;    // the rail the board itself runs on
    int ntc_pct = kUnknown;    // the thermistor, as a percentage of REGN and not a temperature
    const char* input = "";    // "no input", "USB host", "adapter" or "OTG"
    const char* charge = "";   // "not charging", "pre-charge", "fast" or "done"
    bool power_good = false;
  };
  virtual bool charger_detail(ChargerDetail& out) {
    (void)out;
    return false;
  }
  // Sleeps until `at_epoch_ms` (0 = no deadline). **A deep sleep does not return**: the board restarts (docs/90). True when it came
  // back from a light sleep.
  //
  // **It is the only call of a way down** (0.190.15): the idle policy, the card of the system and the `deepsleep` of the prompt all come
  // here, and a board that has **both** doors arms **both** —the hour it was told and the key a person presses— when it has them. Zero
  // is not an hour: it is a board that comes back on a key, and a board with no key and no hour is a board that did not answer this
  // call at all (`can_sleep_with_the_keys` and `deep_powers_off` are how the system knows before asking) (docs/50, docs/60).
  // **`keep_the_panel`** (0.190.19, the owner: *«Do not bring the rails down, that way no changes are seen and no energy is spent»*): a way down that has not
  // touched the glass leaves the panel's supply where it is, so the controller keeps its state and the image it is showing and the next
  // wake has nothing to re-initialise and nothing to repaint. It is the way down of an alarm that runs with nobody in front (docs/50,
  // docs/60).
  virtual bool sleep(SleepMode mode, int64_t at_epoch_ms, bool keep_the_panel = false) = 0;

  // **A nap instead of waiting** (0.190.63, the owner: *«[X] Light sleep instead of wait. Apply lightSleep wherever you can»*): the
  // system spends half its life waiting —the turn of the kernel when there is nothing, the ink of the glass, the margin of the card before cutting
  // the current— and waiting with the processor awake is the easiest current to save on this board: the chip stops the clocks,
  // the RAM and the state are not lost (it is not a reset), and the timer of the RTC brings it back alone. `nap(max_ms)` sleeps at most `max_ms` and
  // **always returns** —unlike `sleep`—, that is, whoever asked for it goes on its way when it comes back.
  //
  // **The doors of the wake are the ones of the board**, and that is why the answer is not the kernel's: a key, the finger on the glass (if it is a
  // door) and the console, because a prompt that does not read while asleep is a prompt that has lost what has been written to it. `can_nap()` is
  // the question —a board that cannot listen to anything while asleep says no, and then the system waits awake as always— and a board
  // that knows nothing of it does not have to do anything: the base answers no and `nap` does not sleep (docs/50, docs/60, docs/95).
  virtual bool can_nap() const { return false; }

  // **If the last way down has restarted the chip, and it is asked once** (0.190.68, docs/85): on a real board a deep sleep does not
  // return —the chip boots—, and the model of the emulator does have to return because the process cannot restart. What this
  // question does is say «this sleep has been a boot» and empty it, that is, the kernel that reads it ends the turn with a
  // `kernel::boot` and does not go on with what was in the RAM. False for every board: there the answer never arrives because the call
  // does not return.
  virtual bool take_the_restart() { return false; }
  // **Which door has woken the board** (0.191.5, and with names in 0.191.11): `esp_sleep_get_wakeup_cause()` says «a line has done it» and
  // that is it, and on a board with three lines armed at once that is the same as saying nothing —the boot line said «a finger on the
  // glass» when what had gone down was the BOOT, or the other way round—. What knows which lines there were is the board, and it is she who answers it.
  //
  // **And the difference is of policy, not of log**: a door that is a person (the key, the finger) means that the glass has to wake up and
  // paint the page; one that is the clock or the timer means that there is nobody and that the glass stays as the sleep left it
  // (docs/30, docs/50, docs/60). A board that does not know it says `kUnknown` and the kernel stays with what its clock says.
  enum class Door : uint8_t { kUnknown = 0, kTimer, kKey, kGlass, kClock, kMore };

  virtual Door the_door_that_opened() const { return Door::kUnknown; }

  virtual bool nap(int32_t max_ms) {
    (void)max_ms;
    return false;
  }

  // **The lock of the nap that the chip does by itself** (0.190.178, the owner: *«let's activate the automatic lightsleep of idf»*): `nap` is a sleep that
  // the kernel asks for and waits on; this pair is the same sleep **without asking for it** — it opens the doors of the board (a key, the glass
  // and the console) and lets the power management of the chip put it to sleep while whoever waits is in the queue. `open_the_nap_doors()` says if the
  // doors could be opened; if it says no, **it must not sleep**, and the kernel waits awake as always. `close_the_nap_doors()` closes them
  // and puts the panel line back to what it was (docs/50, docs/60).
  //
  // **And what does not open does not sleep** (0.190.178): there is no lock to take and no flag for the kernel to forget, because the chip asks
  // the board before every automatic sleep, and a closed lock answers no. That is what keeps the ink of a paint —twenty-millisecond
  // slices the chip must not take (0.190.69)—, a console that has not been quiet, and a port lent to an app out of a light sleep,
  // without any of them having to know that the sleep exists (docs/50, docs/95).
  virtual bool open_the_nap_doors() { return false; }
  virtual void close_the_nap_doors() {}
  // **The long lock: «while I hold it, do not put the chip to sleep»** (0.190.184, the owner: *«Could the lightsleep simply be stopped with a mutex or
  // something like that, right?»* — and yes: it is the `ESP_PM_NO_LIGHT_SLEEP` lock of the power management). It is a different thing from the lock of the turn: that one opens
  // the doors for **one** wait, and this one says «there is none» while it lasts. **It counts**, that is, the console, the keyboard and
  // an app can take it at once and the chip only sleeps when nobody has it (docs/50, docs/60).
  virtual bool hold_no_light_sleep(bool on) {
    (void)on;
    return false;
  }
  // **Who has woken from the last nap** (0.190.178): `nap` knows it because it is the one that has slept; the nap that the chip does by itself does not return through
  // the same call, that is, the question is separate and the board answers it when it knows. Null is «the chip does not know why it has woken up»,
  // which means that it has not slept (docs/50, docs/95).
  virtual const char* the_word_of_the_last_nap() { return nullptr; }

  // Whether this board's deep sleep is a **full power off**: the board does not sleep,
  // it stops being powered and the clock chip's alarm turns it back on (docs/50). It is
  // the least current a board can draw, and it means the wake does not come from the
  // chip's own timer but from the clock, which is why the system says so at boot.
  virtual bool deep_powers_off() const { return false; }

  // **If the idle policy can put this board to sleep** (0.190.272, the owner: *«the M5Paper works great and powers off/deepsleep,
  // this version does not seem to do it well»*). It is a different question from the one above and the difference cost a hole: `deep_powers_off`
  // says **how** the way down is —a real power off, with the chip's clock chip bringing the board back on— and the kernel used it
  // as **if this board can sleep when there is nobody**, that is, the T5 E-Paper S3 Pro, where the deep sleep is a deep sleep
  // of the ESP32 and not a power off, never slept for inactivity: the timer of `Sleep after` did not fire and the board stayed
  // on with the glass lit. **What the policy has to know is whether going down saves the board and whether there is a door to
  // come back**, and that is what `can_sleep_with_the_keys`, `can_wake_on_touch` and the alarm queue answer, which the kernel already looks at
  // afterwards (docs/50, docs/60).
  //
  // The default answer is the usual one —a board that says nothing only sleeps if its way down is a power off—, that is, none
  // of the other five bands changes behaviour for this line (docs/50, docs/60).
  virtual bool can_sleep_on_idle() const { return deep_powers_off(); }
  // Cuts the board's own supply, and **nothing comes back from it**: it is not a sleep, no alarm is
  // armed, and only the button —or the cable, on a board that cannot switch itself off while it is
  // plugged in— brings the board up again (docs/50). False is a board that cannot do it, said out
  // loud instead of looking like it worked: the ATOMs have no hold on their supply and the Paper
  // does not drop while the cable is in.
  virtual bool power_off() { return false; }
  // **If this board knows how to cut its own current, asked without trying it** (0.189.18): `power_off()` is the act, and a
  // board that cannot do it only says so after the picture and the wait —so the shutdown sequence has to know **before** it
  // spends the margin of a card's rest on a board that was never going to be cut—. True is a board with a hold on its own
  // supply; the default is the honest «no» of the one that is powered by its cable (docs/50, docs/75).
  virtual bool can_power_off() const { return false; }
  // **The key that wakes this board** (0.189.25): whether a key a person presses brings the chip back from a deep sleep. It is a
  // capability of the wiring and not a way down of its own: **a board with a key sleeps with `sleep(kDeep, 0)`**, the same call as
  // every other way down (0.190.15), and the board arms the key there along with the hour when it has one (docs/50).
  virtual bool can_sleep_with_the_keys() const { return false; }

  // **Coming back from a deep sleep with the finger** (0.190.16, the owner: *«from DeepSleep it has to be possible to come back always apart from by the alarms, also
  // the physical buttons and optionally the touch panel (false by default) that way the panel does not have to be kept awake»*): whether this board
  // can hear a finger while the chip is asleep. **Off by default and off on every board that does not say otherwise**: hearing a finger
  // means keeping its touch controller awake —and scanning, at the quiet rate— for the whole sleep, which is exactly the current a deep
  // sleep exists to stop. **And the rail of the panel does go down** (`ISurface::rest`, which is what makes the image of the sleep): what stays
  // on is the controller, which is the one that has to see the finger (0.192.0, docs/50, docs/60).
  //
  // The key and the alarm are **not** this switch: a deep sleep always arms them where the board has them, and a board that says false
  // here is a board that comes back on its hour or on a key, never on the glass (docs/30, docs/50).
  virtual bool can_wake_on_touch() const { return false; }
  // **The setting, and every board keeps it** (0.190.17, the owner: *«on koala, atom and matri[x] the parameter is simply ignored»*): the switch of the
  // Battery tab is a setting of the system and not a promise of the wiring, that is, a board that cannot hear the finger **accepts it and
  // leaves it alone** instead of refusing it with an error that a person has to read as if they had done something wrong. The way down
  // is what reads it, and a board whose `can_wake_on_touch()` is false has no arming to do with it (docs/30, docs/50).
  virtual bool wake_on_touch() const { return wake_on_touch_; }
  virtual bool set_wake_on_touch(bool on) {
    wake_on_touch_ = on;
    return true;
  }
  // **The console as a door of the nap** (0.190.147, the owner: *«Put a toggle in Settings->Battery that gives the option to "Wake from
  // UART"»*): a light sleep comes back on a key, on the glass and on the console, and the console is the door a board with no keyboard
  // cannot lose —the prompt is the only way to talk to it—, but it is also a cable, and whoever has the board on a shelf may want the
  // waits to be undone only by a finger. On from the factory, which is what this system did before having the switch (docs/50, docs/60).
  // **The doors of the last sleep, in a sentence that the kernel can save** (0.190.149, the owner: *«when it goes into sleep I lose the serial
  // ... I will never be able to see the log»*). A deep sleep is a **reset**: the line that says which door was already open is gone by the time the
  // cable is plugged back in, and that line is the whole explanation of a board that comes back at once. A board that can keep it in a
  // memory that survives the sleep answers here, once, at the boot that follows it (docs/50, docs/60).
  // **And whoever saves it is the kernel, not the board** (0.190.151, the owner: *«the power button does a reset and everything goes to shit»*): the RTC RAM
  // survives a reset of the chip and **not** a cycle of the power button, which on this board is the supply going away, that is, the
  // text has to end up in the store and the board only has to know how to say it (docs/50, docs/70).
  virtual size_t describe_the_last_sleep(char* out, size_t cap) {
    (void)out;
    (void)cap;
    return 0;
  }
  virtual bool wake_from_uart() const { return wake_from_uart_; }
  virtual bool set_wake_from_uart(bool on) {
    wake_from_uart_ = on;
    return true;
  }
  // **If the console of this board can be a door of the light sleep** (0.190.152): a board whose console is the chip's own USB cannot,
  // because a light sleep stops that peripheral and a byte typed while the chip naps is lost no matter what is armed (docs/50). The
  // switch of the Battery tab is a wish of the person; this is a fact of the wiring, and the arming asks both.
  virtual bool the_console_can_wake() const { return true; }

  // Where this board can be woken from: "timer", "button", "console" or "none".
  // Said by the board, because it is the wiring that decides it (docs/50).
  virtual const char* wakes() = 0;
  // How fast the processor runs, in MHz, and the change of that speed. The steps
  // are the board's: a value it cannot do is refused, and never rounded to the
  // nearest one, because a rounded speed is a lie about what it costs (docs/50).
  virtual uint32_t cpu_mhz() = 0;
  virtual bool set_cpu_mhz(uint32_t mhz) = 0;
  // **The speed is governed by the chip's `esp_pm`** (0.190.175, the owner: *«the cpu can scale itself in esp_idf... activate the option and
  // adapt what we have done by hand»*). A board with the chip's power management answers here and `set_cpu_mhz` is turned into a
  // range of one value; a board without it —the emulator, a build with `CONFIG_PM_ENABLE` off— keeps moving the clock itself, which
  // is what this family did until today (docs/50, docs/60).
  //
  // `min` and `max` are the floor and the ceiling the chip may move between, in MHz. **The chip keeps the tick and the PLLs in step
  // when it changes** —the SPI, the I2C, the I2S and the SDMMC drivers take the `APB_FREQ_MAX` lock around their transactions, so
  // the glass and the card do not care— and the frequency it is on is read with `cpu_mhz()` (docs/50).
  virtual bool set_cpu_range(uint32_t min_mhz, uint32_t max_mhz) {
    (void)min_mhz;
    (void)max_mhz;
    return false;
  }
  // **And when the kernel wants the ceiling and when not** (0.190.175): `on` takes the chip's top-step lock and `off` gives it back, which is the
  // whole of what `hold_cpu` and `rest_cpu` used to do by hand. The chip counts the takes, so asking twice and giving back once leaves
  // it at the top —the same rule the old window had, without a clock to keep (docs/50, docs/60).
  virtual bool hold_cpu_top(bool on) {
    (void)on;
    return false;
  }
  // **If this board scales the clock by itself** (0.190.227, the owner: *«Disable the Dynamic Frequency Scaling for the M5 Atom Lite and the M5
  // Atom Matrix. Only for these two models. Let them always go at 240Mhz»*): the board answers it, which is the one that knows which chip it has underneath. A
  // board that says no **cannot** have a range of frequencies —the kernel asks it for `240` and `240` and that is it— and the kernel does not ask it for any
  // other: the switch of the page and the `power auto` say it and do nothing, because a switch that moves and changes nothing is a
  // lie (docs/50, docs/60).
  virtual bool scales_the_clock() const { return true; }

 protected:
  // **The switch of the finger, which belongs to every board** (0.190.17): kept here and not in each board, because the setting belongs to the system
  // and only the arming belongs to the wiring (docs/30, docs/50).
  bool wake_on_touch_ = false;
  bool wake_from_uart_ = true;
};

// Reserved: implemented when a board with a screen exists (docs/50).
class IDisplay {
 public:
  virtual ~IDisplay() {}
};

// How the glass paints (docs/50). The panel of the Paper has these and they are the whole vocabulary
// of an e-ink refresh: `kInit` is the two-second beginning, `kDu` and `kDu4` are the quick ones for
// text and menus, and `kGc16` is the one that cleans the ghost of the quick ones.
enum class UpdateMode : uint8_t {
  kInit = 0,
  kDu = 1,
  kGc16 = 2,
  kGl16 = 3,
  kGlr16 = 4,
  kGld16 = 5,
  kDu4 = 6,
  kA2 = 7,
};

// **How the pixels arrive at the controller** (0.189.66): the same image can be sent in three ways and each one has its own
// price. It is not the quality of the ink —that is `UpdateMode`— but how the image is carried over the cable, and what wins is measured
// on the board and is not argued (docs/50).
enum class FlushStyle : uint8_t {
  // **One transaction per row**: the usual path and the one that is known to work. Each row pays its prefix and its CS
  // edge, and that is 1 100 µs per row measured on the board (docs/50, docs/95).
  kRows = 0,
  // **Bursts**: a single prefix per stretch and the CS held until the stretch ends. What it costs becomes the cable —800 ns
  // per byte— and the price is that one extra prefix, with the CS held, the controller reads as two pixels and the page
  // slides (measured on 1/11, docs/50).
  kBurst,
  // **Two bits per pixel**: half the bytes, and the controller reads them as four grey levels. **It is the deepest format
  // the controller has** —`IT8951_2BPP 0`, and there is no one-bit value in `IT8951_Defines.h`—, that is, the
  // image has to come down to four tones when sending it (docs/50).
  kBits2,
};

// **The name of a quality**, which is the word the glass speaks: every line of the log says `gl16` and not a
// five, because a number a reader has to look up in a header is a number that says nothing —and the question
// «which quality painted this rectangle?» is the one the log is read for— (docs/50, docs/85).
inline const char* mode_name(UpdateMode mode) {
  switch (mode) {
    case UpdateMode::kInit:
      return "init";
    case UpdateMode::kDu:
      return "du";
    case UpdateMode::kGc16:
      return "gc16";
    case UpdateMode::kGl16:
      return "gl16";
    case UpdateMode::kGlr16:
      return "glr16";
    case UpdateMode::kGld16:
      return "gld16";
    case UpdateMode::kDu4:
      return "du4";
    case UpdateMode::kA2:
      return "a2";
  }
  return "?";
}

// **The ink time of a mode, from the manufacturer's sheet** (docs/50): the ink is what a paint costs and the panel's own table says how long
// it takes to move —120 ms for `du`, 450 for `gc16`—, and that wait is paid **per paint and not per pixel**. It is the base of the cost that a
// glass answers and, when the glass says nothing, the one of the accounts of the kernel (docs/50, docs/95).
inline uint32_t ink_ms_of(UpdateMode mode) {
  switch (mode) {
    case UpdateMode::kDu:
    case UpdateMode::kDu4:
      return 120;
    case UpdateMode::kA2:
      return 290;
    case UpdateMode::kGl16:
    case UpdateMode::kGlr16:
      return 350;
    case UpdateMode::kGc16:
    case UpdateMode::kGld16:
      return 450;
    case UpdateMode::kInit:
      return 0;
  }
  return 0;
}

// A surface an app can draw on, and the paint that puts it on the glass. It is a **surface** and not a
// streaming driver: what is drawn lives in the board's own memory, a rectangle remembers what changed,
// and `flush` sends only that rectangle. An e-ink glass takes 120 to 450 ms to move its ink, so a
// paint is asked for and **not waited on**: `idle()` is how a later turn knows it is done (docs/50).
class ISurface : public IDisplay {
 public:
  virtual uint16_t width() const = 0;
  virtual uint16_t height() const = 0;
  // **The page and the glass are not the same rectangle** (0.190.124): `width`/`height` are what an app draws in —this panel is a portrait page
  // of 540×960 on a landscape glass of 960×540, and the driver turns it— and these two say the size of the ink. A measurement paint speaks of
  // the one of the glass, because that is the one that is paid (docs/50, docs/95).
  virtual uint16_t glass_width() const { return width(); }
  virtual uint16_t glass_height() const { return height(); }
  // 0 is black and 15 is white: the four bits of the panel, which is what every level here means
  // (docs/50).
  virtual void clear(uint8_t level) = 0;
  virtual void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t level) = 0;
  virtual void pixel(uint16_t x, uint16_t y, uint8_t level) = 0;
  // A whole rectangle of 4-bit pixels **that is already drawn**, one byte per two of them and the
  // left one in the high nibble: it is how the view of an app reaches the glass in one pass instead
  // of half a million `pixel` calls (docs/30, docs/50). `stride` is the bytes of a line of the source,
  // which is not always `w / 2` —a rectangle out of a wider canvas is the normal case— and pixels
  // outside the panel are dropped. **`packed` points at the first pixel of the region**, so a source
  // is indexed by its own column and not by the column it lands on: an odd `x` splits a byte with the
  // neighbour, and reading the source with the panel's column is a rectangle of somebody else's
  // pixels (docs/50).
  virtual void blit(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t* packed,
                    uint16_t stride) = 0;
  // Sends what changed and asks for it to be painted, with the mode that says how good it has to
  // look. False when the panel did not take it.
  //
  // **Every write above marks the rectangle it touched**, and this call sends the one rectangle that
  // covers them all and forgets it. With nothing marked there is nothing to paint and nothing is sent:
  // a page nobody asked to be repainted is a page this system does not touch (docs/30, docs/50).
  virtual bool flush(UpdateMode mode) = 0;
  virtual bool idle() = 0;
  // **The pixels that are on the glass, given back** (0.192.59): a row at a time, two pixels a byte and the left one in the high nibble
  // —the packing of every canvas of this system— **in the page's own frame**, so what a caller copies is the picture a person is
  // looking at and not the chip's rectangle. It is the door of a screenshot and of a test, and **it writes nothing to the glass**: what
  // comes back is the image that the controller has drawn. False when this glass cannot give its pixels back (docs/50).
  //
  // The turn is undone by the glass and not by the kernel: `to_glass` is its own, and a glass that returned the image turned would give a file that on
  // the computer is looked at sideways (docs/50, docs/85).
  virtual bool read_row(uint16_t y, uint8_t* packed, uint16_t stride) const {
    (void)y;
    (void)packed;
    (void)stride;
    return false;
  }
  // **The paper, cleaned as much as this panel knows** (0.192.11, the owner: *«I STILL SEE THE SLEEP IMAGE UNDER THE HOME GRID»*): a pass
  // of the whole glass that **does not trust what the driver remembers of it**. A panel driven by a high-level library is born «white»
  // at every boot —`epd_hl_init` puts both buffers at 0xFF—, that is, a `clear(15)` followed by a `gc16` is a diff of nothing, no
  // ink is sent and the log says it has been washed: the drawing of the sleep stays on the glass and the new page falls on top of it. The glass that knows how to clean itself
  // for real says it here with its own cycle; the one that does not does the usual one (docs/50).
  virtual bool wash_the_glass() {
    clear(15);
    return flush(UpdateMode::kGc16);
  }
  // **The turn of the panel** (0.190.140): what a glass has to do when nobody is painting it. This board brings the TPS voltages down there when
  // nobody has painted for a while —the ones a paint raises and that the manufacturer brings down at every update, paying a hundred milliseconds per paint that the UI
  // does not have to pay—. A glass that has nothing to do every turn does not have to answer anything (docs/50, docs/95).
  virtual void poll() {}
  // **A paint that only counts** (0.190.123, the owner: *«I want you to make this 60hz thing possible»*): it paints this area with this quality
  // **without touching what is drawn** —what a paint costs is the area and the mode, and not the content— and it answers the milliseconds it has
  // cost, or zero if this glass does not know how to do a measurement one. It is what `panel bench` uses to say how much each mode costs with the numbers
  // of this panel and not with the ones of a datasheet (docs/50, docs/95).
  virtual uint32_t paint_for_the_count(uint16_t x, uint16_t y, uint16_t w, uint16_t h, UpdateMode mode) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)mode;
    return 0;
  }
  // **How much it will cost to paint this rectangle with this quality, in milliseconds, without painting it** (0.190.142): the answer the kernel
  // needs before it decides whether the regions of a turn go up as one paint or as several. It is not a measurement and it must not block:
  // it is the account of the glass —the ink of the mode, which is paid whole, plus the cable of the pixels— and each controller makes it with its own model.
  // **Zero means that this glass knows nothing of it** and the kernel stays with the conservative rule (docs/50, docs/95).
  virtual uint32_t paint_cost_ms(uint16_t w, uint16_t h, UpdateMode mode) const {
    // The panel's own ink time plus the wire, which is half a byte per pixel of the page at eight hundred nanoseconds a byte (docs/50).
    return ink_ms_of(mode) + (static_cast<uint32_t>(w) * static_cast<uint32_t>(h)) / 2500u;
  }
  // **Whether a partial paint may start where the change is, or has to start at the edge of the glass** (0.179.12):
  // the controller of the Paper was measured to show nothing for a rectangle that does not begin at the left edge
  // of its own image (0.118.7), and that measurement was taken while another fault was in the way —the panel was
  // never selected again after the splash (0.118.9)—, so since then the pixels between that edge and the change are
  // paid with every paint: a column of the page for one cell of a launcher. Which of the two a glass does is a
  // question for the board and not for the kernel, and `panel` at the prompt asks it (docs/30, docs/50).
  virtual bool partial_from_the_box() const { return false; }
  virtual bool set_partial_from_the_box(bool on) {
    (void)on;
    return false;
  }
  // **How the pixels are sent** (0.189.66): `kRows` is what every board that says nothing does, and one that knows more says so and
  // changes it. The question and the change are here and not in the kernel because it is the controller that knows it, and the kernel only orders it
  // (docs/50).
  virtual FlushStyle flush_style() const { return FlushStyle::kRows; }
  virtual bool set_flush_style(FlushStyle style) {
    (void)style;
    return false;
  }
  // **The clock of the bus, in megahertz** (0.189.77): the preparation of a page is 214 ms of cable and 99 of turn (docs/95),
  // that is, the cable is what is left and the only lever on it is the speed of the SPI. The panel accepts up to
  // twenty-four and the reference driver uses them for the data; this project goes at ten because while the
  // handshake was not clear the clock was too much of a variable. **Now it is on purpose**, and it is changed hot to measure the
  // three numbers in a single session on the board (docs/50). Zero means a glass that has no bus, like the one of the emulator.
  virtual uint32_t bus_mhz() const { return 0; }
  // **How much time the gate of the row has to move the ink** (0.190.57), in **nanoseconds**: the source driver holds the codes of
  // a row, but the charge only reaches the ink while the gate of that line is open, that is, this number decides in how many
  // steps the path is split and, therefore, how many greys the glass separates. It is what the manufacturer's driver does not have to count
  // because its row fabrication is already short. Zero is a glass without a gate of its own (docs/50, docs/95).
  // **The VCOM of the panel** (0.190.60), in millivolts: the common voltage of the ink, the number that decides how much of the drive
  // actually lands across the pigment and the only electrical knob a driver can turn. Every panel wants it different —the firmware from the
  // factory lets it be adjusted from its menu— and a value inherited from another unit is a burnt page (docs/50, docs/95).
  // **Which waveform the panel carries** (0.190.134, the owner: *«can you change `epdiy_ED047TC2.h` and if we try the C1? The colours in the C2 do not
  // seem fully right... the 2, 4 and 8 colours look fine, but the 16 not so much»*). Every panel has its table and this board
  // carries two compiled: the **C2** —seven temperatures and three modes— and the **C1** —a single range and five modes, with the monochrome and the
  // `white_to_gl16` that the other does not have—. It can be changed hot because the table is what the driver consults at every paint (docs/50, docs/95).
  virtual const char* waveform() const { return "?"; }
  // **The name of the table that is in this index, or nothing** (0.190.135): so that the prompt can list them all without knowing them.
  // **And how many modes and how many temperature ranges it has** (0.190.136): two questions that the prompt prints next to the name, because choosing a
  // table of another ink without knowing what it carries is guessing (docs/50, docs/95).
  virtual const char* waveform_at(uint8_t index, uint8_t* modes = nullptr, uint8_t* ranges = nullptr) const {
    (void)index;
    (void)modes;
    (void)ranges;
    return nullptr;
  }
  virtual bool set_waveform(const char* name) {
    (void)name;
    return false;
  }
  virtual uint16_t vcom_mv() const { return 0; }
  virtual bool set_vcom_mv(uint16_t mv) {
    (void)mv;
    return false;
  }
  // **The temperature with which the range of the waveform is chosen** (1.0.12): epdiy asks for a number at every paint and the panel has
  // its table split by temperature; a board that says nothing answers the twenty degrees of always, which is what all of them answered
  // until today (the `epd_board_v7` of the T5S3 returns a constant). `temperature_is_measured()` is what distinguishes a real thermometer
  // from the fixed number, and it is what the prompt says; `set_temperature` has one put by hand and `clear_temperature` puts it back
  // to what the board knows (docs/30, docs/50).
  virtual int temperature() const { return 20; }
  // **Three states and not two**: the real thermometer, the number that a person has put by hand, and the fixed number of the board —which is the
  // one this house has painted until today and the one that a glass that knows nothing of it answers (docs/50).
  virtual bool temperature_is_measured() const { return false; }
  virtual bool temperature_is_held() const { return false; }
  virtual bool set_temperature(int celsius) {
    (void)celsius;
    return false;
  }
  virtual bool clear_temperature() { return false; }
  virtual uint32_t gate_ns() const { return 0; }
  virtual bool set_gate_ns(uint32_t ns) {
    (void)ns;
    return false;
  }
  virtual bool set_bus_mhz(uint32_t mhz) {
    (void)mhz;
    return false;
  }
  // **How the surface is turned.** 0, 90, 180 or 270 degrees: the width and height the surface reports are
  // the ones an app draws in, and a surface that turns does the work itself when it sends what changed.
  // A surface that cannot turn says no, and the panel of this board turns in software (docs/50).
  virtual bool set_rotation(uint16_t degrees) {
    (void)degrees;
    return false;
  }
  virtual uint16_t rotation() const { return 0; }
  // Why the last thing that failed failed, in words, for the line the caller writes. Empty when it did
  // not fail. A paint that is refused without a reason is a flash to find out which of five things it
  // was (docs/50).
  virtual const char* last_error() const { return ""; }
  // **The panel goes to sleep, and this is the last thing it is asked** (0.183.0): the controller of the glass has a
  // sleep of its own —`IT8951_TCON_SLEEP` on the Paper— and the maker's own shutdown writes it **before** the rails are
  // cut, because a controller left awake on a supply that is going away keeps asking for what it no longer has. Nothing
  // may paint after it: the controller answers nothing until `SYS_RUN`, which is what a boot writes. A board that is
  // going to stop calls it, and one that is only going to sleep keeps its panel awake, because a deep sleep of this
  // board takes the supply down anyway (docs/50).
  virtual bool rest() { return false; }
};

// One finger on the glass, as the controller reports it (docs/50): where it is, how much of the
// glass it covers, and which of the fingers of this gesture it is. The number matters on a panel
// that reports five at once: it is what tells `the same finger moved` from `one finger went and
// another came` (docs/50).
struct TouchPoint {
  uint16_t x = 0;
  uint16_t y = 0;
  // The area the chip measured under the finger. It is a size and not a pressure: the controller
  // counts how much of the glass is covered, and two people pressing equally hard give two sizes
  // (docs/50).
  uint16_t size = 0;
  uint8_t id = 0;
};

// The glass of the board. The chip measures by itself and keeps its last frame until somebody takes
// it, so this is a **read and not a wait**: the kernel asks in its own turns and the answer is what
// the glass has now (docs/50, docs/30).
class ITouch {
 public:
  virtual ~ITouch() {}
  // How many fingers the glass reports at once.
  virtual uint8_t max_points() const = 0;
  // The frame the coordinates come in: what the controller was configured with, which is the panel
  // in its own portrait and not the way the board is held (docs/50).
  virtual uint16_t width() const = 0;
  virtual uint16_t height() const = 0;
  // The points that are down now, up to `capacity`; 0 when nobody is touching. A frame that is
  // taken is cleared, so a stale finger is never read twice (docs/50).
  virtual uint8_t read(TouchPoint* out, uint8_t capacity) = 0;
  // **How often this glass can have news** (0.174.4): a controller that scans the panel by itself hands over the frame
  // of its last scan and keeps it until a read takes it, so a caller that asks twice inside one scan can only be told
  // what the last read already said —and on this board that read is 400 microseconds of a hundred-kilohertz bus shared
  // with the clock, the FRAM and the air sensor (docs/50, docs/95). Zero is "this glass does not say", and then the
  // caller asks on every turn, which is what every glass did before.
  virtual uint32_t scan_ms() const { return 0; }
  // **Whether the glass warns instead of being asked** (0.188.0): a controller whose interrupt line is wired answers a
  // read that has nothing to hand over **without touching the bus**, so the caller can ask it on every turn and take a
  // frame on the turn it lands instead of up to a scan later. False is a glass that has to be asked at the rate
  // `scan_ms` says, because every ask is the status of the chip on a bus shared with the clock, the FRAM and the sensor
  // (docs/50, docs/95). **It is not called `interrupts()`** because Arduino has that name taken by a macro of its own.
  virtual bool warns() const { return false; }
  // **How many warnings of the line had no frame behind them** (0.189.86): a wire that falls with nobody on the glass is a
  // wait of twenty milliseconds per warning, and it is invisible in any other number. A glass with no line says nothing
  // (docs/50, docs/95).
  virtual uint32_t false_warnings() const { return 0; }
  // **Whether the frame that was just handed over is of a finger that is still there** (0.83.0). A controller that
  // scans the glass by itself hands over the frame of its last scan, and a finger that came down and went away
  // between two reads is a tap that is **already over** when the caller hears about it: `true` here would say the
  // release comes later, and a keyboard of one press per finger would swallow the next tap. A panel that cannot
  // tell says `true`, which is the safe answer —a frame is a finger until the panel says otherwise— (docs/50).
  virtual bool finger_still_down() const { return true; }
  // **Take what the chip has and let its warning line go** (M5Unified #91): a controller that keeps a frame unread
  // keeps the line it warns on asserted —and some pulse it again while nobody reads—, and a deep sleep armed on
  // "this line low" would wake at once, and again on every attempt. It is a read that hands nothing to anybody;
  // a glass with no such line answers false (docs/50).
  virtual bool flush() { return false; }
  // **And what has to be done after the chip has slept** (0.190.74): a light sleep, the GPIO the line is on is armed as a **level** wake and left
  // that way —`gpio_ll_wakeup_enable` writes the pin's interrupt type and `gpio_wakeup_disable` does not put it back—, that is, the falling
  // edge that this line had stops being an edge and the panel stops answering (what left the touch of the Paper dead twice).
  // This call puts the configuration it had back: a line that does not need it does nothing (docs/50, docs/95).
  virtual void rearm() {}
  // **The glass can be turned off** (0.190.105): a touch controller that scans its glass by itself costs about a milliamp forever, and a
  // deep sleep that is **not** listening for a finger has no reason to pay it. `sleep_now` is the chip's own sleep command and
  // `wake_up` is its own way back —the manufacturer's driver does exactly this pair (`writeCommand(0x05)` and a pulse on the line,
  // `TouchDrvGT911::sleep`/`wakeup`)—; a glass that has no such thing answers false and nothing is done (docs/50, docs/60).
  virtual bool sleep_now() { return false; }
  virtual bool wake_up() { return false; }
  // **The rate of the scans** (0.190.107, the owner: *«add to Settings->Input a toggle that puts "Adaptative touch scan", this option
  // activates or deactivates the behaviour of the panel of lowering the sensitivity and raising it when there is a finger. Leaving the panel at maximum speed
  // while the device is awake»*): true is the glass that lowers the rate when there is nobody and raises it with a finger; false is the one that stays
  // at the maximum while the system is awake. **Who commands during the sleep is the sleep** and not this switch —each mode configures the glass
  // as it needs it—, and a glass that knows nothing of it does nothing (docs/30, docs/50, docs/60).
  virtual void set_adaptive_scan(bool on) { (void)on; }
  // **And the lowest rate, asked for by whoever has to sleep** (0.190.107): a deep sleep that is listening for a finger wants the glass at its
  // floor and not at the speed of a person who is awake, whatever the switch says (docs/50, docs/60).
  virtual void quiet_now() {}
  // **The glass with the light on** (0.190.119, the owner: *«does it take so long to answer? it looks like polling»*). A panel that nobody
  // looks at can scan itself slowly; one that has the light on is a panel that a person is looking at and that **waits for half a scan and not a whole
  // one** for every frame of the finger. `brisk` asks for the maximum of the table (twenty hertz) and leaves it when the light goes off; and the one that does not
  // know it —a glass that cannot be configured— does nothing (docs/30, docs/50, docs/60).
  virtual void set_brisk(bool on) { (void)on; }
};

// Where a key sits, said the same way on every board: the board is a box and a
// key is on one of its six faces, at one of the five places of that face. An app
// that wants "up" to mean one thing and "left" another has to be able to ask
// (docs/30, docs/50).
enum class Face : uint8_t { kFront = 0, kBack = 1, kLeft = 2, kRight = 3, kTop = 4, kBottom = 5 };

// The five places of a face: the middle and the four sides of it.
enum class Spot : uint8_t { kCentre = 0, kUp = 1, kDown = 2, kLeft = 3, kRight = 4 };

// How a key is built. The one button of the ATOM and the three of the Paper's
// dial are the same kind of contact, and they are not the same thing to touch: a
// simple key is one key, and a compound one is several keys of a single component,
// which is why they share a group (docs/50).
enum class KeyKind : uint8_t { kSimple = 0, kCompound = 1 };

const char* face_name(Face face);
const char* spot_name(Spot spot);
const char* kind_name(KeyKind kind);

// What a person does to this board, and what the board says back. Both are
// optional: a board without them returns nullptr and leaves the capability off
// (docs/50).
class IInput {
 public:
  virtual ~IInput() {}
  // How many keys the board has: one on the ATOM, three on the Paper. Key 0 is
  // the main one, and it is the one the system counts taps on, because three
  // taps of a side key is a menu and three of the middle one is "get out"
  // (docs/30).
  virtual uint32_t count() = 0;
  // True while that key is held. The board debounces it, so the same press
  // answers the same in every turn the kernel asks in (docs/50).
  virtual bool pressed(uint32_t key) = 0;
  // How long it has been held, in ms, or 0 when it is not held or the key does
  // not exist (docs/50).
  virtual int64_t held_ms(uint32_t key) = 0;

  // Where the key is and how it is built, so an app can give a function to a
  // position instead of to a number (docs/30).
  virtual Face face(uint32_t key) = 0;
  virtual Spot spot(uint32_t key) = 0;
  virtual KeyKind kind(uint32_t key) = 0;
  // Keys of the same physical component share a group: the three of the Paper's
  // dial are group 0, and a board with two separate buttons has two groups.
  virtual uint32_t group(uint32_t key) = 0;
};

// **What a light is** (0.190.106, the owner: *«The leds can be declared as "backlight", that way the system can identify which led to use to
// light the screen»*): a **light of the board** says things —the breath of the boot, the SOS of an error, the colour an app asks
// for— and a **backlight** lights the glass and says nothing: what it does is a level a person chooses, not a message. The system needs
// to tell them apart to know which one to leave on, and a board says it in its descriptor and not in the kernel's code (docs/30, docs/50).
enum class LedRole : uint8_t {
  kLight,
  kBacklight,
};

inline const char* led_role_name(LedRole role) {
  return (role == LedRole::kBacklight) ? "backlight" : "light";
}

// One light or a strip of them. The system paints **the whole light** with one
// colour, so the driver of a board with one LED and the driver of a board with
// twenty-five are the same interface and the policy grows nothing (docs/50).
class ILed {
 public:
  virtual ~ILed() {}
  // **What this light is** (0.190.106): the board answers, and the default is the light that says things, which is what every board
  // before this one has (docs/30, docs/50).
  virtual LedRole role() const { return LedRole::kLight; }
  // How many lights the board has: one on the ATOM Lite, twenty-five on the Matrix.
  virtual uint32_t count() = 0;
  // The highest a channel may be driven at. It is a hardware limit and not a
  // taste: the panel of the Matrix heats up above the maker's number (docs/50),
  // and the system does not let an app go past it. 255 on a light that has no
  // such limit.
  virtual uint32_t max_value() = 0;
  // Paints every light with one colour. False when the board cannot.
  virtual bool fill(uint8_t r, uint8_t g, uint8_t b) = 0;
  // One light, for a board that has more than one. False when there is no such
  // index.
  virtual bool pixel(uint32_t index, uint8_t r, uint8_t g, uint8_t b) = 0;
  // Sends what has been painted: one frame is one write on the wire (docs/75).
  virtual void show() = 0;
};

// The inertial sensor: which way is down and how fast the board is turning. It is
// not on every board —the ATOM Lite has none, the Matrix has a MPU6886— and the one
// that lacks it returns nullptr and leaves the capability off (docs/50).
class IImu {
 public:
  virtual ~IImu() {}
  // Acceleration in g on the three axes, turn rate in degrees per second, and the
  // temperature the chip measures in degrees Celsius (it is in the same burst of
  // registers, so it costs nothing). False when the sensor did not answer.
  virtual bool read(float& ax, float& ay, float& az, float& gx, float& gy, float& gz,
                    float& celsius) = 0;
};

// The **extra** memory of the board —the PSRAM of the M5Paper— with the three numbers that are not
// the same and that people confuse (docs/75):
//
//   - `chip_bytes` is what the chip says it has, which is what a datasheet prints;
//   - `total_bytes` is what the CPU can **address**, which is what the system can hand out;
//   - `free_bytes` is what is left of that.
//
// On this family the first and the second do not match: the ESP32's window for external RAM is
// **4 MB**, so a board that carries 8 MB keeps four of them behind the bank switcher of the chip,
// and memory that moves under a pointer cannot be given to an app (docs/50, docs/75). All zero on a
// board with no extra memory, which is the truth about the hardware and not an error.
//
// **And behind the bank switcher there are the other four** (0.190.173): `himem_bytes` is what the
// chip can use for `himem`, `himem_free_bytes` what nobody has taken and `himem_window_bytes`
// the address space that the bank has to map blocks there —`CONFIG_SPIRAM_BANKSWITCH_RESERVE` pages of
// 32 KB—. Zero in the three means that this chip has no bank (the ESP32-S3 does not have one) or that there is no PSRAM,
// which is the same answer for whoever asks (docs/50, docs/75).
struct ExtraMemory {
  uint32_t chip_bytes;
  uint32_t total_bytes;
  uint32_t free_bytes;
  uint32_t himem_bytes;
  uint32_t himem_free_bytes;
  uint32_t himem_window_bytes;

  // **An `ExtraMemory out;` that fills only the first three has to say zero to the rest**: the HALs that
  // have no bank switcher ask for a reading and fill in what they have, and none of them has to
  // remember every field that another board added (docs/50).
  ExtraMemory()
      : chip_bytes(0),
        total_bytes(0),
        free_bytes(0),
        himem_bytes(0),
        himem_free_bytes(0),
        himem_window_bytes(0) {}
};

// **32 KB is the block of the bank switcher** (the `ESP_HIMEM_BLKSZ` of the ESP32): the smallest unit that the chip can
// map there and, therefore, the one of any address that goes through it. It lives here and not in the ESP32 header because the kernel
// —which compiles on the emulator— has to know what size the block it asks to test is (docs/50, docs/75).
const uint32_t kExtraMemoryBlockBytes = 0x8000;

// **The memory that is behind the bank switcher of the chip, as a region that is read and written in pieces**
// (0.190.174). The chip can only have a window of it mapped at a time, so there is **no pointer to give**: the door takes
// an offset and copies. That is why it is not `pal::IExtraMemory` —a heap promises a pointer that stays put— and why the
// session memory, which was built around offsets from the first day (`block:read(offset, n)`), is what lives here: a cache
// of a launcher does not need to be one piece, it needs to be able to give a piece at a time (docs/50, docs/75).
class IBankedMemory {
 public:
  virtual ~IBankedMemory() {}
  virtual uint32_t size() const = 0;
  // **The bytes that have been copied**, which are fewer than `bytes` when the region ends: a read that runs past the end is a
  // read that answers what there was and not an error (docs/30).
  virtual uint32_t read(uint32_t offset, void* out, uint32_t bytes) = 0;
  virtual uint32_t write(uint32_t offset, const void* in, uint32_t bytes) = 0;
};

// The air around the board: how warm it is and how wet. It is not on every board —the Paper has an
// SHT30 and the ATOMs have nothing— and a board without one returns nullptr from `sensor()` and
// leaves the capability off (docs/50).
//
// **It is a reading and not a policy**: the chip measures when it is asked and holds no state, so
// there is nothing to switch on, nothing to keep warm and nothing to turn off afterwards. The one
// thing the driver has to say is how long asking costs, and it says it in docs/50.
class ISensor {
 public:
  virtual ~ISensor() {}
  // The temperature in degrees Celsius and the relative humidity in percent. False when the chip
  // did not answer, or answered with a crossed CRC, which is the same thing to an app: no number is
  // better than a wrong one (docs/30).
  virtual bool read(float& celsius, float& humidity) = 0;
};

class IPlatform {
 public:
  virtual ~IPlatform() {}
  // The board this build runs on, by the name the board has in platformio.ini
  // (`board = ...`) — or the name of the board of its family that differs in what the
  // app can touch (`m5stack-atom-matrix`). The PC build answers the model it was told
  // to stand in for: it is never "emulator", which is not a board anybody can flash
  // (docs/50, docs/85).
  virtual const char* id() const = 0;
  // The chip family this board belongs to ("esp32"). It is what an app means when
  // its manifest says it runs on "esp32": every board of the family accepts it
  // (docs/40). The emulator is not a chip of its own and answers the family of the model
  // it is, because that is what it is imitating.
  virtual const char* family() const = 0;
  // True only in the PC build: no real clock, no real flash, no real port. It is what
  // tells an app that the board under `id()` is a fake.
  virtual bool emulator() const = 0;
  // The board names this band answers to, which is what an app's `boards` list is
  // matched against. A board answers with its own `id()` and nothing else, and the emulator
  // does the same with the model it was told to be: one name, so an app is accepted or
  // refused on the PC exactly as it would be on the glass (docs/40, docs/85).
  virtual uint32_t board_count() const { return 1; }
  virtual const char* board_name(uint32_t index) const {
    return (index == 0) ? id() : nullptr;
  }
  // **The supply of the board is held from here and as early as the boot can** (0.189.24): a board that latches its own power
  // —the Paper does, with a pin and a switch that gives up about a second after the key— dies in the middle of a boot that
  // takes longer than that to reach the platform, and a cable hides it because the cable is what is feeding it. The kernel
  // calls this **before anything else**, and a board whose power does not depend on a pin does nothing (docs/50).
  virtual void hold_the_power() {}
  // **And why the chip has restarted** (0.190.68): what the ESP32 answers (`esp_reset_reason`) when there is hardware, and what the model
  // of the emulator says when there is not. The base answers «the current has come back», which is the truth of a board that does not know how to say it.
  virtual ResetCause reset_cause() const { return ResetCause::kPowerOn; }
  // **If a paint is work or is waiting, and the board says it** (0.190.39). A glass with a controller paints from its own
  // memory: the chip hands the rectangle over and waits for ink it cannot hurry, that is, the bottom step of the processor is
  // what it has to do. A glass **without** a controller is the opposite: the chip is the driver —it turns the frame into the
  // panel's codes row by row and feeds the peripheral— and the same full page measured on the T5 E-Paper S3 Pro costs **2,67 s
  // at 80 MHz and 1,2 s at 240**. **The question is of the board and not of the glass or of the driver**: two boards can carry the
  // same panel and the same driver and not cost the same —the chip, the bus, the peripheral and the memory are of the board—, and for
  // that the thing that decides the speed is who pays for it (docs/50, docs/95). False by default: all the previous boards have a
  // controller and do not change behaviour.
  virtual bool a_paint_is_work() const { return false; }
  virtual const Caps& caps() const = 0;
  virtual uint32_t heap_limit_kb() const = 0;
  // The extra memory of the board, as the board sees it (docs/75). The interpreter puts its big
  // blocks there and an app is told what is left; it is the board that answers, so the emulator answers
  // what the model carries (docs/85).
  virtual ExtraMemory extra_memory() const { return ExtraMemory(); }
  // **A test and not a policy** (0.190.173): it writes and reads back `bytes` of the memory that is not
  // addressable —the four megabytes behind the bank switcher of the chip— and says if what comes back is the
  // one that went there. It is the same as the `system/himem` example of the IDF does. `false` means «this chip does not
  // have it» or «there is not enough», which for whoever asks is the same answer, and that is why the board that
  // does not have it does not have to do anything: the value here is already its own (docs/50, docs/75).
  virtual bool extra_memory_round_trip(uint32_t bytes) {
    (void)bytes;
    return false;
  }
  // **A region of the bank, bought with a size and given back at the end** (0.190.174): `nullptr` means that this chip does not have a
  // bank switcher or that there is not enough free memory, and whoever asks stays where it was. What comes back is of the HAL and is not
  // freed: it is given back with `close_banked_memory`, which is what makes a region not be left without an owner (docs/50, docs/75).
  virtual IBankedMemory* open_banked_memory(uint32_t bytes) {
    (void)bytes;
    return nullptr;
  }
  virtual void close_banked_memory(IBankedMemory* block) { (void)block; }
  virtual IClock* clock() = 0;
  virtual IStorage* storage(const char* mount) = 0;
  virtual IKeyValue* nvs() = 0;
  virtual INet* net() = 0;
  // **And the radio that is not a network** (0.190.179): the keyboard of Bluetooth, which is null on every board that does not have the
  // radio in its build —the emulator, and the bands that have not enabled it— (docs/50).
  virtual IBluetooth* bluetooth() { return nullptr; }
  // **And the radio that only listens** (0.192.49): the SX1262 of the T5S3, which is not a network and has no way of
  // transmitting from here. Null everywhere where the chip is not, which is what a page has to be able to know before
  // drawing a spectrum (docs/30, docs/50).
  virtual ILora* lora() { return nullptr; }
  // **And the receiver of the sky, when the board carries one** (0.192.63): `nullptr` is what a board without a module has to say, and what
  // makes `kCapGps` not turn on (docs/50).
  virtual IGps* gps() { return nullptr; }
  // **And the radio that sends sound** (0.200.75): null on every board that does not carry the A2DP in its build, that is, all but the
  // ATOM Lite with Bluedroid (docs/50, docs/80).
  virtual IA2dp* a2dp() { return nullptr; }
  // **And the sensor of the image** (1.1.0): `nullptr` is what a board without a camera has to say, and what makes `kCapCamera`
  // not turn on (docs/47, docs/50).
  virtual ICamera* camera() { return nullptr; }
  // **And the notifications of the phone** (26/12/2026): only the `android-device` model has them, so `nullptr` is the
  // answer of every other board and what makes `kCapNotifications` not turn on (docs/50, docs/85).
  virtual INotifications* notifications() { return nullptr; }
  // **And the phone as a launcher** (26/12/2026): the apps of the phone, the door to start one and the home screen.
  // `nullptr` on every board that is not a phone (docs/50, docs/85).
  virtual ILauncher* launcher() { return nullptr; }
  // **And the accessibility service of the phone** (26/12/2026): the picture of its screen, which is what Android gives
  // through `takeScreenshot` and nothing else can. `nullptr` on every board that is not a phone (docs/50, docs/85).
  virtual IAccessibility* accessibility() { return nullptr; }
  // **And the clipboard of the phone** (26/12/2026): the words the person copied there. `nullptr` on every board that is
  // not a phone, and that is what keeps `kCapClipboard` from turning on (docs/50, docs/85).
  virtual IClipboard* clipboard() { return nullptr; }
  // **And the microphone of the phone** (27/12/2026): the sound the person speaks, recorded by Android. `nullptr` on
  // every board that is not a phone, and that is what keeps `kCapMicrophone` from turning on (docs/50, docs/85).
  virtual IMicrophone* microphone() { return nullptr; }
  // **And the web service and the mDNS** (1.1.0): they are not hardware, they are network stack, and that is why they are not a `kCap*`. Null where the build
  // does not carry them, which is what an app has to be able to ask before mounting a server (docs/47, docs/50).
  virtual IWebServer* web() { return nullptr; }
  virtual IMdns* mdns() { return nullptr; }
  virtual IPower* power() = 0;
  virtual ISurface* display() = 0;
  virtual ILed* led() = 0;
  virtual IInput* input() = 0;

  // **If the keys of this board are for the page** (0.190.103, the owner: *«on this board we only have one real physical button, it is no use
  // for the focus. On this board there is no option for focus with buttons»*): a dial of three keys walks the ring and the middle one presses
  // what has it, and that asks for a set of keys thought for that. **True by default**, because that is what the Paper does from the first day;
  // a board with a real key —or with the BOOT of the chip— says no, and then every press goes to the app as it went before there
  // was a ring: the promise of `button.wait`, the queue of whoever has taken it or the `on_button` (docs/30, docs/50).
  virtual bool keys_are_for_the_page() const { return true; }

  // **If the case has a button under the glass** (0.190.110, the owner: *«under the panel there is a circle that looks like a touch button, and it is false. It
  // is not a button, but it is so small that when you press it, with the tip of the finger you touch the touch panel»*): some cases draw a circle under the screen
  // that is not a button and is pressed through the glass, and that is a property of the case and not of the touch —the Paper has the same glass and
  // **does not** have any circle there—. False by default: a board says it and the system makes the key for it (docs/30, docs/50).
  virtual bool a_button_under_the_glass() const { return false; }
  virtual IImu* imu() = 0;
  // The ambient sensor, when the board has one. The default is nullptr because that is what a
  // board without it has to say, and a board that has it overrides this (docs/50). `const` because
  // the capabilities ask it too, and a board is not changed by being asked what it has.
  virtual ISensor* sensor() const { return nullptr; }
  // The glass of the board, or nullptr when it has none (docs/50). It is not pure for the same
  // reason as `sensor()`, and it is **not announced** as a capability yet: the chip answers and its
  // frame is known, but a name an app can ask for has to come with the call that uses it, and a
  // touch means nothing without something drawn under it — the panel (docs/90).
  virtual ITouch* touch() const { return nullptr; }
  // **What one instruction of the interpreter costs when this band has to simulate a processor it is
  // not running on**, in nanoseconds: zero on a board, where the time is the real one, and a number on
  // an emulator that is paying for it, scaled by `power()->cpu_mhz()` (docs/85).
  virtual uint32_t simulated_instruction_ns() { return 0; }
};

// **The name with which this board presents itself to the world** (1.1.0, docs/47): the same one that the Bluetooth keyboard uses
// (`lunokOS-A1B2`, from the last two bytes of the eFuse) and the one that an app shows in the URL of a camera. **It is not a preference and
// it is not saved anywhere**: there is a single name per board and the chip gives it. The ESP32 HAL installs it when the platform starts and a
// band that says nothing answers the name of the board of `platformio.ini`, which is the truth of a build that knows nothing more.
using BoardNameFn = void (*)(char* out, size_t cap);
void set_board_name(BoardNameFn fn);
void board_name(char* out, size_t cap);

// Implemented once per board library (hal_atom, hal_emulator).
IPlatform& platform();

}  // namespace hal

// What a battery voltage means: the curve that turns millivolts into a percentage. It is
// here and not in a board because it is about a cell and not about a chip (docs/50).
#include "hal/battery.h"

// Dates and epochs: the maths a clock chip needs, and the same reason to live here (docs/50).
#include "hal/civil.h"
#include "hal/alarm.h"

#endif  // LUNOK_HAL_HAL_H
