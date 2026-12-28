// The network policy of the system: one attempt, one deadline, and the answer
// given as a promise. docs/30 has the rule; this file is the rule in code.
#include "kernel/meter.h"
#include "kernel/net.h"

#include <stddef.h>
#include <stdio.h>
#include <new>
#include <string.h>

#include "kernel/cfg.h"
#include "kernel/fs_ops.h"
#include "kernel/led.h"
#include "kernel/log.h"
#include "kernel/power.h"
#include "kernel/serial.h"
#include "kernel/shell.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"
#include "pal/pal.h"
#include "qr/qr.h"

namespace kernel {
namespace net {
namespace {

hal::INet* g_net = nullptr;
hal::IClock* g_clock = nullptr;
uint32_t g_caps = 0;

// What the system is doing with the radio, one thing at a time. Provisioning and
// connecting are the same wait from the app's side: the deadline runs from the
// moment it asked (docs/30, docs/50).
// `kRefused` is a job the radio would not take: the answer is given in the next
// turn and not inside the call that asked, because at that moment nobody is
// listening yet (docs/30).
enum Phase : uint8_t {
  kIdle = 0,
  kConnecting = 1,
  kProvisioning = 2,
  kScanning = 3,
  kRefused = 4,
  kNtp = 5,
  kHttp = 6
};

Phase g_phase = kIdle;
// **Where the provisioning in progress stands** (0.189.56): the bar's Bluetooth rune is lit while a provisioning is running over
// the Bluetooth radio and not over the access point, and that is a fact of the request and not of the state of the radio.
hal::ProvTransport g_prov_transport = hal::ProvTransport::kBle;
int64_t g_deadline_ms = 0;

int64_t now_ms() {
  // The RTC chip, read once a turn (docs/30, docs/50).
  meter::Scope scope(meter::kClockMono);
  return (g_clock != nullptr) ? g_clock->monotonic_ms() : 0;
}

// ------------------------------------------------------------------ the queue
// The radio belongs to the system and an app (or the shell) only **asks**: the
// requests go into one FIFO, they are done one at a time, and the radio is on
// only while there is something in it. Without this, two things that both want
// the radio fight, and the radio stays on after the last one has its answer
// (docs/30, docs/90).
enum RequestKind : uint8_t {
  kReqNone = 0,
  kReqConnect,
  kReqConnectStored,
  kReqProvision,
  kReqScan,
  kReqAdd,
  kReqForget,
  kReqNtp,
  kReqHttp,
};

// **The log of the queue** (0.197.7, the owner: *«I want logs when wifi or ble turn on or off. I want to know which app has
// put what in the request queue. I want to know when the request is resolved»*): three questions and three lines, all with the same
// prefix and with the name of the job, so that a `log` explains on its own who turned the radio on, who asked for what and how it ended
// (docs/30, docs/50, docs/75).
//
// **And what is never written there is the address**: `kReqHttp` carries `appid=` in `url` when the request is from an app that talks to a
// service with a key, and a line in the log is a line somebody reads later (docs/50, docs/70).
const char* kind_name(RequestKind kind) {
  switch (kind) {
    case kReqConnect:
      return "connect";
    case kReqConnectStored:
      return "connect to the stored network";
    case kReqProvision:
      return "provisioning";
    case kReqScan:
      return "scan";
    case kReqAdd:
      return "add a network";
    case kReqForget:
      return "forget the network";
    case kReqNtp:
      return "ntp";
    case kReqHttp:
      return "http";
    default:
      return "nothing";
  }
}

// **Who asks**: the app in front, or the prompt. A system job that does not come from any app —the NTP of the boot, for
// posar un cas— diu «the system».
const char* who_is_asking() {
  const char* id = shell::app_id();
  if (id != nullptr && id[0] != '\0') return id;
  return "the prompt";
}

// ---------------------------------------------------------- the networks the board knows
// **One list and not one network** (0.200.47, the owner: *«I want several to be saved and for it to connect to the first one that
// works, the list has to have a "pointer" that points to the last one that worked»*): the board keeps a handful of networks
// and remembers **which one worked last**, and the pointer is what keeps the second time from starting with the one that is not there.
//
// **In the NVS and not in a file** (docs/70): it is the same box where the system already saves the network it has (`lunoknet/ssid`) and what
// `nvs` shows a person. Two keys and that is it: `list` with the networks and `last` with the name of the last one that worked.
//
// **And the format is text of one line per network** —`ssid`, a tab, the key— so that it can be read with `nvs` without any
// tool. An ssid with a tab or a line break cannot be written there: it is refused and said, which is better than saving a
// thing that would later be read split in two (docs/50).
const uint8_t kNetworksMost = 8;
const char kListNamespace[] = "lunoknet";
const char kListKey[] = "list";
const char kLastKey[] = "last";
// The size of the blob: eight networks of a tab and a line break each, and the passphrase is at most 64 bytes (docs/50).
const size_t kListCap = kNetworksMost * (33 + 65 + 2) + 1;

struct KnownNet {
  char ssid[33];
  char pass[65];
};

KnownNet g_nets[kNetworksMost];
uint8_t g_nets_count = 0;
int8_t g_nets_last = -1;  // the one that worked last, and the start of the next round
bool g_nets_loaded = false;

hal::IKeyValue* the_store() { return hal::platform().nvs(); }

// The blob of `list` inside the array of networks, and the text of it inside the blob. A line with no tab is a network with
// no password, which is an open one and not a broken line (docs/50).
void parse_nets(const char* text) {
  g_nets_count = 0;
  const char* p = text;
  while (*p != '\0' && g_nets_count < kNetworksMost) {
    const char* end = p;
    while (*end != '\0' && *end != '\n') ++end;
    if (end > p) {
      KnownNet& one = g_nets[g_nets_count];
      const char* tab = p;
      while (tab < end && *tab != '\t') ++tab;
      size_t len = static_cast<size_t>(tab - p);
      if (len >= sizeof(one.ssid)) len = sizeof(one.ssid) - 1;
      memcpy(one.ssid, p, len);
      one.ssid[len] = '\0';
      one.pass[0] = '\0';
      if (tab < end) {
        const char* from = tab + 1;
        size_t plen = static_cast<size_t>(end - from);
        if (plen >= sizeof(one.pass)) plen = sizeof(one.pass) - 1;
        memcpy(one.pass, from, plen);
        one.pass[plen] = '\0';
      }
      if (one.ssid[0] != '\0') ++g_nets_count;
    }
    p = (*end == '\n') ? end + 1 : end;
  }
}

void load_nets() {
  if (g_nets_loaded) return;
  g_nets_loaded = true;
  g_nets_count = 0;
  g_nets_last = -1;
  hal::IKeyValue* kv = the_store();
  if (kv == nullptr) return;
  char text[kListCap] = {0};
  size_t len = 0;
  {
    meter::Scope scope(meter::kKvGet);
    if (kv->get(kListNamespace, kListKey, text, sizeof(text) - 1, len) && len > 0) {
      text[len] = '\0';
      parse_nets(text);
    }
  }
  char last[33] = {0};
  size_t last_len = 0;
  meter::Scope scope(meter::kKvGet);
  if (kv->get(kListNamespace, kLastKey, last, sizeof(last) - 1, last_len) && last_len > 0) {
    last[last_len] = '\0';
    for (uint8_t i = 0; i < g_nets_count; ++i) {
      if (strcmp(g_nets[i].ssid, last) == 0) g_nets_last = static_cast<int8_t>(i);
    }
  }
}

bool save_nets() {
  hal::IKeyValue* kv = the_store();
  if (kv == nullptr) return false;
  char text[kListCap];
  size_t used = 0;
  text[0] = '\0';
  for (uint8_t i = 0; i < g_nets_count; ++i) {
    const int wrote = snprintf(text + used, sizeof(text) - used, "%s\t%s\n", g_nets[i].ssid, g_nets[i].pass);
    if (wrote <= 0 || static_cast<size_t>(wrote) >= sizeof(text) - used) return false;
    used += static_cast<size_t>(wrote);
  }
  {
    meter::Scope scope(meter::kKvSet);
    if (!kv->set(kListNamespace, kListKey, text, used)) return false;
    if (g_nets_last >= 0 && g_nets_last < static_cast<int8_t>(g_nets_count)) {
      const char* name = g_nets[g_nets_last].ssid;
      if (!kv->set(kListNamespace, kLastKey, name, strlen(name))) return false;
    } else {
      kv->erase(kListNamespace, kLastKey);
    }
    kv->commit();
  }
  return true;
}

int8_t find_net(const char* ssid) {
  if (ssid == nullptr) return -1;
  for (uint8_t i = 0; i < g_nets_count; ++i) {
    if (strcmp(g_nets[i].ssid, ssid) == 0) return static_cast<int8_t>(i);
  }
  return -1;
}

// **A network that cannot be written is said and not saved** (docs/50): a tab or a line break in an SSID would come back as two
// networks the next boot, and a name that changes its meaning is worse than a name that was refused.
bool a_name_that_fits(const char* ssid) {
  if (ssid == nullptr || ssid[0] == '\0') return false;
  if (strlen(ssid) >= 33) return false;
  for (const char* p = ssid; *p != '\0'; ++p) {
    if (*p == '\t' || *p == '\n' || *p == '\r') return false;
  }
  return true;
}

// The longest address a request can carry. The board refuses anything longer, so
// the two are the same number and a page is never asked for with half an address
// (docs/30).
const uint32_t kNetUrlCap = 192;

// The longest path inside a volume that a page can be written to. It is shorter than the VFS's own
// limit because a copy of it rides in every request of the queue, and the queue lives in the RAM the
// board has and not in the PC's (docs/75).
const uint32_t kSinkPathCap = 96;

// **The slot for the expected certificate** (1.1.7, docs/47): a page is one at a time, and what this one carries must not be carried by
// every node of the queue (docs/75).
const size_t kNetCertCap = 1024;
char g_cert_pem[kNetCertCap] = {0};
// **What a POST carries** (26/12/2026, the DeepSeek chat): the body and the headers live here and not in the block of the
// queue, because **a page is one at a time** —a second one is refused with `E_BUSY` before it is pushed— and a kilobyte of
// body inside every job would be a kilobyte paid by the pages that carry nothing (docs/30, docs/75). **Two kilobytes
// since 26/12/2026** (the agent mode of the chat): the request of a tool round trip carries the prompt, the message and
// the definition of the tools, which is twice what a plain conversation carries (docs/30, docs/50).
// **How much a POST may carry is the build's** (27/12/2026, the owner: *«l' espai del cos esta limitat?»* and then
// *«fes-ho»*): two kilobytes on the boards, where the RAM is the `.bss` of a chip that is already counting, and sixteen
// on the emulator and the phone —`LUNOK_POST_CAP`, set in `platformio.ini` and in the CMake of the APK—, where the
// conversation with the model travels in this body and a session of ten turns does not fit in two (docs/30, docs/50, docs/86).
#ifndef LUNOK_POST_CAP
#define LUNOK_POST_CAP 2048
#endif
const uint32_t kHttpPostCap = LUNOK_POST_CAP;
const uint8_t kHttpHeaders = 2;
const uint8_t kHttpHeaderNameCap = 32;
const uint8_t kHttpHeaderValueCap = 160;
// **One byte more than the cap** (26/12/2026): a body of exactly `kHttpPostCap` is allowed and the `'\0'` goes after it.
char g_post_body[kHttpPostCap + 1] = {0};
uint32_t g_post_len = 0;
char g_header_name[kHttpHeaders][kHttpHeaderNameCap] = {{0}};
char g_header_value[kHttpHeaders][kHttpHeaderValueCap] = {{0}};
uint8_t g_header_count = 0;

struct Request {
  RequestKind kind = kReqNone;
  char ssid[33] = {0};
  char pass[65] = {0};
  char pop[33] = {0};
  char server[64] = {0};
  char url[kNetUrlCap] = {0};
  // How many bytes of the page the caller is willing to hold (docs/75).
  uint32_t max_bytes = 0;
  // **Where a page that does not fit goes**: the unit and the path inside it, both resolved when the
  // request was made, so a place that cannot be written is a refusal and not a page lost at the end
  // (docs/30, docs/70).
  hal::IStorage* sink = nullptr;
  char sink_rel[kSinkPathCap] = {0};
  hal::ProvTransport transport = hal::ProvTransport::kBle;
  uint32_t timeout_ms = 0;
  // **A POST and not a GET** (0.199.3): the orders of a media server are a verb with no body, and this is the flag that
  // carries it down to the client of the board (docs/30).
  bool post = false;
  // **The body and the headers belong to this page and to no other** (28/12/2026): `http_send` is the only door that
  // arms them, and a `http_post` behind it must not find the slot still full (docs/30).
  bool post_payload = false;
  // **The encryption without validating the origin belongs to this request and to no other** (1.2.5): it travels inside the job, not in a global, that is
  // a page that asks for `insecure` cannot make the next one —the weather, the map, a tweet— connect blindly. It is what
  // the owner asks with every right: *«you use https but ignoring the self-signed only in this request?»* (docs/30, docs/47).
  bool insecure = false;
  // Who is waiting for the answer: the shell's callback, or `nullptr` when it is
  // an app and the answer is a promise. They cannot both be waiting, because a
  // command does not run on top of an app (docs/30).
  Done done = nullptr;
  // True when the work needs the network: the request gets on it first (with what
  // the board has stored) and lets go of it afterwards like everything else. A
  // time server is a task of the queue, not a reason to keep the radio on
  // (docs/75).
  bool needs_network = false;
  // Which of the two steps of such a request is running.
  bool on_the_network = false;
};

// **The queue is a list of blocks and not eight fixed places** (0.197.0, the owner: *«make the queue dynamic in PSRAM»*): eight places of half
// a kilobyte asked for at boot for a queue that in practice carries one —`push` refuses while another one runs, because a promise
// of Lua has only one place to arrive—, that is, what was paid for was a block of four kilobytes for a job. Now every job
// asks for its piece when it arrives and gives it back when it has been answered, and the ceiling is the memory (with a safety number, so that an app
// cannot fill the PSRAM with requests) (docs/30, docs/75).
const uint8_t kQueueMost = 16;

struct Queued {
  Queued* next = nullptr;
  Request request;
};

// **A block of this port does not arrive at zero** and the `.bss` does, that is each node is built in its block with placement new and not
// with a `memset`: `Request` has default values and the compiler is right to refuse the sweep (docs/30, docs/75).
Queued* g_front = nullptr;
Queued* g_back = nullptr;
uint8_t g_count = 0;

// **The three seconds of margin** (0.197.0, the owner: *«wait some 3 of margin, if it receives no more tasks, close the wifi»*): the window was in the
// design of the first day and the code closed the radio **on the first empty turn**, which is what made him see that `wifi connect` was
// disconnecting «almost immediately». Now it closes when there have been three seconds with no work, and not before (docs/30, docs/75).
int64_t g_quiet_ms = 3000;
// When the last job was answered, or -1 while there is work (or the radio is somebody else's).
int64_t g_empty_at_ms = -1;
// **The association attempts** (0.197.0, the owner: *«If the last one failed it is not cancelled, it retries 3 times and if not then it goes
// back»*): three tries before the answer is that there is no network, inside the deadline of the job —not three deadlines—, and that is it.
const uint8_t kAttempts = 3;
uint8_t g_attempts = 0;

// **The round over the list of networks** (0.200.47): the state lives here because `finish` —which is the one that closes it— is far above
// the code that makes it run. They are four numbers and a pair of names, and none of them survives the request (docs/30, docs/50).
int8_t g_round_at = -1;     // the network being tried
uint8_t g_round_seen = 0;   // how many of them this round has already asked the radio for
bool g_round_open = false;  // the request that is running is a round of networks
// The pair of the attempt in hand: `poll` looks at the state three turns later, that is it cannot live on the stack of the one that
// began it (docs/30, docs/75).
char g_round_ssid[33];
char g_round_pass[65];
Request g_current;               // the one that is running
// **This is the flag of the jobs and not the switch** (0.190.221): it says that this kernel turned the radio on to do something and that it has not
// let it go yet, and `poll` closes it when the queue is empty. The switch of the person is another thing and lives in `kernel::net::radio_on/
// off/is_on` and in `cfg/wifi` (docs/30, docs/50).
bool g_radio_on = false;         // the radio was used and has not been switched off
// **If a person turned the radio on** (0.200.15): `radio_on()` is the real switch —the one of the prompt and the one of the card— and it did not
// write anywhere, that is the quiet window closed it again when the queue became empty and the radio that a person had
// asked for switched itself off. `cfg::wifi_on()` is no use for this: the word is put by `cfg::set_wifi_on`, which is another path, and
// what this file has to remember is **who asked for it** (docs/30, docs/50).
bool g_asked_by_a_person = false;
Done g_pending_done = nullptr;   // the waiter of the next request the shell pushes

// The page that is being downloaded, and the one that has just arrived. The body
// belongs to the board until the answer is given, and the kernel never keeps it
// (docs/75).
uint32_t g_http_op = 0;
int g_http_status = 0;
const char* g_http_body = nullptr;
uint32_t g_http_body_len = 0;
// **The page that went to a file**: where it is, so whoever waited for it can open it. It is one path
// and not one per request because a page is one at a time —`page_pending()` is what keeps it so— and
// the queue lives in the board's RAM (docs/30, docs/75).
bool g_http_saved = false;
char g_http_saved_path[kSinkPathCap] = {0};
// **What the board said about the page that did not arrive** (0.200.62): the driver answers `E_IO` and knows
// whether the volume was full, refused the file or stopped in the middle; this is that sentence on its way to
// the app's error table (docs/30, docs/70, docs/75).
char g_http_note[128] = {0};

void start_next();
bool begin(Request& request);
bool begin_a_round(int8_t from);
bool advance_the_round();

// Why the last request could not start. A task that needs the network and has none
// to use says `E_NONET`; anything else is a busy radio (docs/30).
const char* g_refuse = "E_BUSY";

// How long the association gets after the phone has handed the credentials over.
// Twenty seconds is a normal association with room to spare, and it is short
// enough that a person is not left looking at a prompt that never comes back.
const int64_t kProvConnectMs = 20000;

// When the request that is running began, for the line that says how long it took.
int64_t g_started_ms = 0;

void finish(bool up, const char* code, int32_t count = -1) {
  // **A round does not survive its request** (0.200.47): the next request that asks for the network has to start its own
  // round, and an open round of a job that has already been answered would make the next connection look at the networks of another one.
  g_round_open = false;
  // A request that needs the network has two steps: get on it, then do the work.
  // This is the end of the first one, so the second begins here and the answer is
  // not given yet (docs/30, docs/75).
  if (g_current.needs_network && !g_current.on_the_network) {
    g_phase = kIdle;
    g_deadline_ms = 0;
    if (up) {
      g_current.on_the_network = true;
      g_deadline_ms = now_ms() + static_cast<int64_t>(g_current.timeout_ms);
      if (!begin(g_current)) g_phase = kRefused;
      return;
    }
    // The network did not come up, so the task cannot be done. It falls through to
    // the ordinary answer below, with the second step taken off: answering by
    // calling itself again was a stack overflow (measured, 31/10).
    g_current.needs_network = false;
  }

  const Done waiter = g_current.done;
  const RequestKind kind = g_current.kind;
  // **And when it is resolved** (0.197.7): the answer, its code and how long it took —the three numbers that tell a slow line from a
  // refusal without reading anything else— (docs/30, docs/75).
  log_printf(pal::kLogInfo, "NET", "%s answered %s%s%s in %d ms (%d left)", kind_name(kind), up ? "yes" : "no",
             (code != nullptr) ? ": " : "", (code != nullptr) ? code : "",
             static_cast<int>((g_started_ms > 0) ? (now_ms() - g_started_ms) : 0), static_cast<int>(g_count));
  // **And if nothing is left in the queue, the window of the three seconds begins here** (0.197.0): what closes the radio is not the end of a job but
  // three seconds without another one, that is two jobs in a row pay a single association (docs/30, docs/75).
  if (g_count == 0) g_empty_at_ms = now_ms();
  g_phase = kIdle;
  // Done with the radio: the light goes back to what it was saying before
  // (docs/30).
  led::set_state(led::State::kOff);
  g_deadline_ms = 0;
  g_current.kind = kReqNone;
  g_current.done = nullptr;
  g_current.needs_network = false;
  if (waiter != nullptr) {
    waiter(up, code, (count > 0) ? static_cast<uint32_t>(count) : 0u);
  } else if (kind == kReqHttp) {
    // A page is not a yes or a number: it is a status and a body —or the file it went to when it was
    // too big for the heap—, and the app gets them as a table (docs/30).
    luabind::http_progress(up, code, g_http_status, g_http_body, g_http_body_len,
                           g_http_saved ? g_http_saved_path : nullptr,
                           (g_http_note[0] != '\0') ? g_http_note : nullptr);
  } else {
    luabind::net_progress(up, code, count);
  }
  // A page that has been read goes back to the board here, after whoever was
  // waiting has read it and **before** the next request starts: the buffer was
  // only lent, and a second page must not find the first one holding the task
  // (docs/75).
  if (kind == kReqHttp && g_http_op != 0) {
    g_net->http_release(g_http_op);
    g_http_op = 0;
    g_http_status = 0;
    g_http_body = nullptr;
    g_http_body_len = 0;
    g_http_saved = false;
    g_http_saved_path[0] = '\0';
    g_http_note[0] = '\0';
  }
  // The next one starts in this same turn: a chain of requests costs no time.
  start_next();
}

// What the interpreter may promise an app. A board that can fetch a page carries
// esp-tls in this build, so the two bits go together: there is no second switch
// for TLS and docs/50 says what it costs.
uint32_t features() {
  uint32_t bits = 0;
  if (g_net != nullptr) bits |= luabind::kNetWifi;
  if ((g_caps & static_cast<uint32_t>(hal::kCapProvisioning)) != 0) bits |= luabind::kNetProv;
  if ((g_caps & static_cast<uint32_t>(hal::kCapHttp)) != 0) {
    bits |= luabind::kNetHttp | luabind::kNetTls;
  }
  // **And what this build can listen for and announce** (1.1.0, docs/47): it is not a capability of the hardware but of the build, and that is
  // why it is asked to the tables the kernel has installed and not to the table of the HAL.
  if (luabind::offers("web")) bits |= luabind::kNetWeb;
  if (luabind::offers("mdns")) bits |= luabind::kNetMdns;
  return bits;
}

bool ip_address(char* out, size_t cap) {
  if (g_net == nullptr) return false;
  return g_net->wifi_ip(out, cap);
}

int32_t signal() {
  if (g_net == nullptr) return 0;
  return g_net->wifi_rssi();
}

uint8_t state_code() {
  if (g_net == nullptr) return 0;
  return static_cast<uint8_t>(g_net->wifi_state());
}

// The payload the Espressif app reads from the QR: the schema of wifi_prov_mgr,
// nothing invented here (docs/50).
void build_payload(const char* pop, const char* service, hal::ProvTransport transport, char* out,
                   size_t cap) {
  // The schema of wifi_prov_mgr, nothing invented here: the app reads `transport`
  // and looks for the board over the access point or over Bluetooth (docs/50).
  snprintf(out, cap, "{\"ver\":\"v1\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"%s\"}",
           service, pop, (transport == hal::ProvTransport::kBle) ? "ble" : "softap");
}

// Two modules in one character of the terminal, with half blocks: a phone needs
// squares, and a terminal character is twice as tall as it is wide (docs/50).
// Room for version 7 (45 modules a side, 122 bytes at level M): the provisioning
// payload is about 70, so this is twice what is needed and far from the 9 KB that
// a symbol of version 20 would take from a board with 320 KB (docs/75).
const uint32_t kQrSide = 45;

// **The 2 025 bytes of the symbol are asked for when it is drawn and given back at the end** (0.190.202, the owner: *«look for things kept
// statically and make them dynamic, move to psram everything you can»*). It was a fixed table in the `.bss` of a board of 320 KB for
// a function that has been called once in its life —when provisioning shows the code—, that is what is always paid for is what
// is never used. The door is the usual one, `pal::extra_memory()`, which gives PSRAM when the board has it and the memory at home when not.
void print_qr(const char* payload) {
  pal::IConsole* console = serial::console();
  if (console == nullptr) return;
  uint8_t* modules = static_cast<uint8_t*>(pal::extra_memory().allocate(kQrSide * kQrSide, true));
  if (modules == nullptr) return;
  qr::Info info;
  if (!qr::encode(payload, qr::Level::kM, qr::Mode::kAuto, modules, kQrSide * kQrSide, info)) {
    pal::extra_memory().release(modules);
    // No QR is better than a wrong one: the payload goes out as text and the
    // person can type it into the app.
    const char kCannot[] = "the payload does not fit a QR; type it into the app:\r\n";
    console->write(kCannot, sizeof(kCannot) - 1);
    console->write(payload, strlen(payload));
    console->write("\r\n", 2);
    return;
  }
  const uint32_t side = info.side;

  const char* kTop = "\xE2\x96\x80";     // upper half block
  const char* kBottom = "\xE2\x96\x84";  // lower half block
  const char* kFull = "\xE2\x96\x88";    // full block
  const uint32_t quiet = 2;
  char line[(qr::kMaxSide + 2 * 4) * 3 + 2];

  // The quiet zone is part of the symbol for a scanner, so it is printed.
  for (uint32_t r = 0; r < quiet; ++r) {
    size_t used = 0;
    for (uint32_t c = 0; c < side + quiet * 2; ++c) line[used++] = ' ';
    line[used++] = '\r';
    line[used++] = '\n';
    console->write(line, used);
  }

  for (uint32_t row = 0; row < side; row += 2) {
    size_t used = 0;
    for (uint32_t c = 0; c < quiet; ++c) line[used++] = ' ';
    for (uint32_t col = 0; col < side; ++col) {
      const bool top = modules[row * side + col] != 0;
      const bool bottom = (row + 1 < side) && modules[(row + 1) * side + col] != 0;
      const char* glyph = " ";
      size_t len = 1;
      if (top && bottom) {
        glyph = kFull;
        len = 3;
      } else if (top) {
        glyph = kTop;
        len = 3;
      } else if (bottom) {
        glyph = kBottom;
        len = 3;
      }
      memcpy(line + used, glyph, len);
      used += len;
    }
    for (uint32_t c = 0; c < quiet; ++c) line[used++] = ' ';
    line[used++] = '\r';
    line[used++] = '\n';
    console->write(line, used);
  }

  for (uint32_t r = 0; r < quiet; ++r) {
    size_t used = 0;
    for (uint32_t c = 0; c < side + quiet * 2; ++c) line[used++] = ' ';
    line[used++] = '\r';
    line[used++] = '\n';
    console->write(line, used);
  }
  pal::extra_memory().release(modules);
}


// Provisioning on a board that already knows a network is not an error: it goes
// straight to connecting with what is stored, which is what the person asked for
// (docs/50).
bool begin_provision(const Request& request) {
  const char* pop = (request.pop[0] != '\0') ? request.pop : nullptr;
  const hal::ProvTransport transport = request.transport;
  g_prov_transport = transport;
  char service[32];
  service[0] = '\0';
  g_deadline_ms = now_ms() + static_cast<int64_t>(request.timeout_ms);
  // **To have a network is to have the list full** (0.200.47): the provisioning of a phone is no longer the only door that leaves a network
  // saved, that is the question is whether the system knows any and not whether the driver has a single one (docs/50).
  if (network_count() > 0 || g_net->prov_provisioned()) {
    if (network_count() > 0) return begin_a_round(-1);
    if (!g_net->wifi_start_stored()) {
      g_deadline_ms = 0;
      return false;
    }
    g_phase = kConnecting;
    return true;
  }
  const char* proof = (pop != nullptr && pop[0] != '\0') ? pop : "lunokos";
  if (!g_net->prov_start(proof, service, sizeof(service), transport)) {
    g_deadline_ms = 0;
    return false;
  }
  g_phase = kProvisioning;

  // The QR goes out on the console before the access point is up, so the person
  // can point the phone at it and not type anything (docs/50).
  char payload[128];
  build_payload(proof, service, transport, payload, sizeof(payload));
  pal::IConsole* console = pal::system().console();
  if (console != nullptr) {
    // The app has to be the one of the transport: the QR of a Bluetooth board read
    // with the SoftAP app leads nowhere (docs/50).
    const char kHeaderBle[] = "scan this with the ESP BLE Provisioning app:\r\n";
    const char kHeaderAp[] = "scan this with the ESP SoftAP Provisioning app:\r\n";
    if (transport == hal::ProvTransport::kBle) {
      console->write(kHeaderBle, sizeof(kHeaderBle) - 1);
    } else {
      console->write(kHeaderAp, sizeof(kHeaderAp) - 1);
    }
  }
  print_qr(payload);
  return true;
}

// Drops everything and takes the radio off the network. It is what an app's death
// means and what `wifi stop` means: nobody is waiting for an answer, the queue is
// not anybody's, and a radio that stays on with nothing to do is the energy that
// docs/75 does not want to spend. The credentials stay where they are, and the
// next person that wants the network asks for it again (docs/30, docs/75).
void stop_all() {
  if (g_net == nullptr) return;
  const Phase was = g_phase;
  g_phase = kIdle;
  g_deadline_ms = 0;
  // **And what was waiting, given back** (0.197.0): a queue that is dropped is every block of the list given back to the extra memory.
  while (g_front != nullptr) {
    Queued* node = g_front;
    g_front = node->next;
    pal::extra_memory().release(node);
  }
  g_back = nullptr;
  g_count = 0;
  g_pending_done = nullptr;
  g_radio_on = false;
  g_empty_at_ms = -1;
  g_current.kind = kReqNone;
  g_current.done = nullptr;
  if (was == kProvisioning) g_net->prov_stop();
  if (was == kHttp && g_http_op != 0) {
    // A page that nobody is going to read: the board drops it (docs/75).
    g_net->http_release(g_http_op);
    g_http_op = 0;
    g_http_status = 0;
    g_http_body = nullptr;
    g_http_body_len = 0;
    g_http_saved = false;
    g_http_saved_path[0] = '\0';
  }
  g_net->wifi_disconnect();
}

void cancel() { stop_all(); }

bool drop() {
  if (g_net == nullptr) return false;
  g_phase = kIdle;
  g_deadline_ms = 0;
  g_empty_at_ms = -1;
  if (g_net->prov_state() == hal::ProvState::kRunning) g_net->prov_stop();
  return g_net->wifi_disconnect();
}

bool is_provisioned() {
  if (g_net == nullptr) return false;
  return network_count() > 0 || g_net->prov_provisioned();
}

// Forgetting is a request like the rest, but it has nothing to wait for: it is
// done the moment it starts (docs/30).
// **And now it can be one network or all of them** (0.200.47): with a name it goes out of the list and the radio keeps whatever else there
// is; without one it is the old `wifi forget`, which empties the list and the copy the driver has in the flash (docs/50).
void begin_forget(const char* ssid) {
  if (ssid != nullptr && ssid[0] != '\0') {
    const bool gone = network_forget(ssid);
    // The driver's copy is the one that worked last, and a name that is gone from the list cannot stay there: a board that
    // says `network: casa` after `wifi forget casa` is a board that lies (docs/50).
    char driver_ssid[33] = {0};
    if (gone && g_net->wifi_stored_ssid(driver_ssid, sizeof(driver_ssid)) &&
        strcmp(driver_ssid, ssid) == 0) {
      g_net->prov_forget();
    }
    finish(gone, gone ? nullptr : "E_NONET");
    return;
  }
  const bool gone = g_net->prov_forget();
  const bool list = network_forget(nullptr);
  finish(gone || list, (gone || list) ? nullptr : "E_BUSY");
}

// Pushes one request. False only when the queue is full or there is no radio:
// "later" is not "no", and that is the whole point of the queue (docs/30).
bool push(const Request& request) {
  // One request at a time, and one waiter: an app has a single promise slot, so a
  // second ask is refused with E_BUSY instead of being queued into a promise that
  // would never be settled (docs/30). The FIFO is here so the system can chain its
  // own work and so the radio knows when there is nothing left to do.
  if (g_net == nullptr || g_phase != kIdle || g_count >= kQueueMost) return false;
  pal::MemoryTag who_asks(pal::kMemoryNet);
  void* block = pal::extra_memory().allocate(sizeof(Queued), true);
  if (block == nullptr) return false;  // no memory for the queue is «later», not «no» (docs/30, docs/75)
  Queued* node = new (block) Queued();
  node->request = request;
  if (g_back != nullptr) {
    g_back->next = node;
  } else {
    g_front = node;
  }
  g_back = node;
  ++g_count;
  log_printf(pal::kLogInfo, "NET", "%s asks for %s: %d in the queue", who_is_asking(), kind_name(request.kind),
             static_cast<int>(g_count));
  // **The window is cancelled when work arrives** (0.197.0): a job that lands inside the three seconds is a radio that does not have to
  // be closed and opened again (docs/75).
  g_empty_at_ms = -1;
  // It begins now and not in the next turn: a caller that asks how the radio is
  // right after asking has to hear the truth (measured in an app: `status off`
  // when a connection had just been asked, 31/10).
  start_next();
  return true;
}

Request make(RequestKind kind, uint32_t timeout_ms, bool needs_network) {
  Request request;
  request.kind = kind;
  request.timeout_ms = timeout_ms;
  request.needs_network = needs_network;
  // The waiter the shell left for this request, if any.
  request.done = g_pending_done;
  g_pending_done = nullptr;
  return request;
}

// Begins the request that is at the front. False when the radio refused it, and
// then the answer goes out at once: a request that cannot start must not wait for
// a deadline nobody is going to meet (docs/30).
// **A request of the radio is metered by what it asks of the device**: a scan, a page or the hour. The
// wait for an answer is not in this number —the request is a promise, and the promise carries its own
// time until it settles (docs/30).
uint8_t request_meter(uint8_t kind) {
  switch (kind) {
    case kReqScan:
    case kReqConnect:
    case kReqConnectStored:
    case kReqAdd:
    case kReqForget:
      return meter::kNetWifi;
    case kReqHttp:
      return meter::kNetHttp;
    case kReqNtp:
      return meter::kNetNtp;
    default:
      return meter::kNetWifi;
  }
}

// ---------------------------------------------------------------- the round of networks
// **One whole round and that is it** (0.200.47, the owner: *«make it connect to the first one that works for it ... A circular list, that is
// gone over a single time on each attempt ... If they are all tried and it finds none it stops trying»*): the round starts at the
// network that worked last, tries each one **once**, stops at the first that comes up, and gives up when it has been all the
// way round. The pointer moves when one answers, and it is the only memory needed —there is no counter of times or of time—.

// **The next one of the circle**, and that is it: it is the one place that decides which network is asked for, the first one included —
// `g_round_at` starts one place *before* the one the round has to begin at, and the rest is the same path (docs/50).
bool ask_the_next() {
  while (g_round_seen < g_nets_count) {
    const int8_t at = static_cast<int8_t>((g_round_at + 1) % g_nets_count);
    g_round_at = at;
    ++g_round_seen;
    snprintf(g_round_ssid, sizeof(g_round_ssid), "%s", g_nets[at].ssid);
    snprintf(g_round_pass, sizeof(g_round_pass), "%s", g_nets[at].pass);
    log_printf(pal::kLogInfo, "NET", "trying %s (%u of %u)", g_round_ssid, static_cast<unsigned>(g_round_seen),
               static_cast<unsigned>(g_nets_count));
    // **The radio that says no at once does not waste anybody's turn**: it moves on to the next network, and the round ends when
    // all the ones there are have been asked for (docs/50).
    if (!g_net->wifi_start(g_round_ssid, g_round_pass)) continue;
    g_deadline_ms = now_ms() + g_current.timeout_ms;
    g_phase = kConnecting;
    return true;
  }
  return false;
}

// **The pair the radio has is also a network of the system** (0.200.48): a network that came in by provisioning lives in the
// driver's copy and nowhere else, that is the first time the system needs it it moves it to the list and from there on
// everything is one —a single list, a single pointer and `wifi forget` that erases what is seen (docs/50).
int8_t take_the_driver_pair() {
  if (g_net == nullptr) return -1;
  char who[33] = {0};
  char key[65] = {0};
  if (!g_net->wifi_stored_pair(who, sizeof(who), key, sizeof(key))) return -1;
  const int8_t at = network_add(who, key);
  if (at >= 0) log_printf(pal::kLogInfo, "NET", "the network the radio had is now in the list (%s)", who);
  return at;
}

// **Where the round begins**: at the pointer, or at the network a person has named. `from` is -1 for the pointer (docs/50).
bool begin_a_round(int8_t from) {
  load_nets();
  // **An empty list and a network in the driver is a network that has not been written yet**: it is the case of a board that has just received
  // the pair of a phone, and what the system does is take it before deciding that it has none (docs/50).
  if (g_nets_count == 0) {
    const int8_t taken = take_the_driver_pair();
    if (taken >= 0 && from < 0) from = taken;
  }
  if (g_nets_count == 0) {
    // **A board that only has the network of a phone keeps connecting** (0.200.47): a network that came in by provisioning
    // lives in the radio's own copy and not in the list, that is the round of an empty list is the usual door. Without
    // this, a board set up with a phone and a reboot could not be connected any more (docs/50).
    if (!g_net->wifi_start_stored()) return false;
    g_phase = kConnecting;
    return true;
  }
  int8_t at = from;
  if (at < 0 || at >= static_cast<int8_t>(g_nets_count)) at = (g_nets_last >= 0) ? g_nets_last : 0;
  g_round_open = true;
  g_round_seen = 0;
  g_round_at = (at == 0) ? static_cast<int8_t>(g_nets_count - 1) : static_cast<int8_t>(at - 1);
  if (!ask_the_next()) {
    g_round_open = false;
    return false;
  }
  return true;
}

// The one after the network that has just failed, or false when the round is spent (docs/50).
bool advance_the_round() {
  if (!g_round_open) return false;
  if (ask_the_next()) return true;
  g_round_open = false;
  return false;
}

bool begin(Request& request) {
  meter::Scope scope(request_meter(request.kind));
  // **The firewall of the radio** (1.0.16, the owner: *«These buttons are firewalls, if these are not ON, no app can use the services»*):
  // with the key of the panel off no job of any page raises the radio —not a scan, not a download, not the hour—, because the switch
  // must really be what it says. The refusal has a name of its own (`E_NORADIO`) so that a page can say «open the Wi-Fi» instead of «the radio does not
  // answer», which is what was read when the radio was fine and what was missing was the permission (docs/30, docs/50).
  if (!cfg::wifi_on()) {
    log_printf(pal::kLogInfo, "NET", "the wifi key of the panel is off, and nothing of the radio may work");
    g_refuse = "E_NORADIO";
    return false;
  }
  // **The radio goes up and it is said for whom** (0.197.7): the first line a person needs when the board "does nothing" is whether the
  // radio was brought up at all and on whose behalf (docs/30, docs/50).
  if (!g_radio_on) {
    log_printf(pal::kLogInfo, "NET", "the radio goes up for %s (%s)", kind_name(request.kind), who_is_asking());
  }
  g_radio_on = true;
  // The light says the radio is working: on a board with no screen, "is it doing
  // something?" is the first question a person asks (docs/30, docs/50).
  led::set_state(led::State::kRadio);
  // The first step of a request that needs the network: on it, with what the board
  // has stored. The step is marked as taken either way, because a request that
  // finds itself already on the network has had it too: leaving the mark off made
  // the answer start the request a second time and the second start was refused as
  // busy (measured on the PC, 31/10).
  if (request.needs_network && !request.on_the_network) {
    if (!is_up()) {
      // **A job that wants the network also goes round the round** (0.200.47): before it asked for the network stored in the driver and that was it, that is
      // a download was left with no network if the one there was not the good one. The round is the same for everybody
      // (docs/30, docs/50).
      if (!begin_a_round(-1)) {
        // No stored network to get on with, so this task cannot be done at all.
        g_refuse = "E_NONET";
        return false;
      }
      return true;
    }
    request.on_the_network = true;
  }
  switch (request.kind) {
    case kReqConnect:
      if (!g_net->wifi_start(request.ssid, request.pass)) return false;
      g_phase = kConnecting;
      return true;
    case kReqConnectStored: {
      // **`wifi connect <ssid>` begins the round for that one** and `wifi connect` for the pointer (docs/30, docs/50).
      int8_t from = -1;
      if (request.ssid[0] != '\0') {
        load_nets();
        from = find_net(request.ssid);
        if (from < 0) {
          g_refuse = "E_NONET";
          return false;
        }
      }
      return begin_a_round(from);
    }
    case kReqAdd: {
      // **Saving it and trying it is the same command**, and the round begins with the one just given: if it works, the pointer
      // goes there and the next time it is begun with it; if not, the rest of the list has its chance (docs/30, docs/50).
      const int8_t at = network_add(request.ssid, request.pass);
      if (at < 0) {
        g_refuse = "E_INVAL";
        return false;
      }
      return begin_a_round(at);
    }
    case kReqScan:
      if (!g_net->wifi_scan_start()) return false;
      g_phase = kScanning;
      return true;
    case kReqProvision:
      return begin_provision(request);
    case kReqForget:
      begin_forget(request.ssid);
      return true;
    case kReqNtp:
      if (!g_net->ntp_start(request.server)) return false;
      g_phase = kNtp;
      return true;
    case kReqHttp: {
      hal::HttpOpts opts;
      opts.timeout_ms = request.timeout_ms;
      opts.max_bytes = request.max_bytes;
      opts.post = request.post;
      opts.cert_pem = (g_cert_pem[0] != '\0') ? g_cert_pem : nullptr;
      opts.insecure = request.insecure;
      opts.sink = request.sink;
      opts.sink_path = (request.sink != nullptr) ? request.sink_rel : nullptr;
      // **The body and the headers go to the board**, which copies them into its own work: these buffers are the
      // kernel's and outlive the call (docs/50).
      if (request.post && request.post_payload && g_post_len > 0) {
        opts.post_body = g_post_body;
        opts.post_len = g_post_len;
      }
      if (request.post && request.post_payload && g_header_count > 0) {
        static const char* names[kHttpHeaders];
        static const char* values[kHttpHeaders];
        for (uint8_t i = 0; i < g_header_count && i < kHttpHeaders; ++i) {
          names[i] = g_header_name[i];
          values[i] = g_header_value[i];
        }
        opts.header_names = names;
        opts.header_values = values;
        opts.header_count = g_header_count;
      }
      g_http_op = g_net->http_get_start(request.url, opts);
      if (g_http_op == 0) return false;
      g_phase = kHttp;
      return true;
    }
    default:
      return false;
  }
}

void start_next() {
  while (g_phase == kIdle && g_count > 0) {
    Queued* node = g_front;
    if (node == nullptr) {
      g_count = 0;
      return;  // a queue that is not there holds nothing (docs/75)
    }
    g_current = node->request;
    g_front = node->next;
    if (g_front == nullptr) g_back = nullptr;
    --g_count;
    // **The block of the job is given back at once**: what runs is the copy of `g_current`, that is the queue only holds alive what has not
    // begun yet (docs/75).
    pal::extra_memory().release(node);
    g_attempts = 0;
    g_empty_at_ms = -1;
    g_started_ms = now_ms();
    g_deadline_ms = (g_current.timeout_ms > 0) ? g_started_ms + g_current.timeout_ms : 0;
    // **What a radio that is really working on something else says**, and the answer when nobody knows better
    // (0.152.4): the line below could only make it worse, and it did.
    g_refuse = "E_BUSY";
    if (begin(g_current)) return;
    // The radio refused it. The answer is given in the next turn: the one who
    // asked may still be inside its own call (docs/30).
    // **And it says which refusal it was** (0.118.10): `begin` sets `E_NONET` when the request needed a network and
    // the board has none, and the driver hands back its own words when it has them —`the radio did not come up
    // (ESP_ERR_NO_MEM)` is not a busy radio—. **The driver speaks only when it has something to say**: this line used
    // to write `E_BUSY` over the `E_NONET` of `begin` whenever the driver was silent, which is the normal case, so
    // `ntp` without a network answered `no time came back, E_BUSY` and sent a person to look at the radio for a
    // network that was not there (found by the two tests of the emulator that had been red for it, 8/11).
    const char* why = g_net->last_error();
    if (why != nullptr && why[0] != '\0') g_refuse = why;
    g_phase = kRefused;
  }
}

}  // namespace

// ---------------------------------------------------------------- the public face of the list
uint8_t network_count() {
  load_nets();
  return g_nets_count;
}

bool network_at(uint8_t index, char* ssid, size_t cap) {
  return network_at(index, ssid, cap, nullptr, 0);
}

// **The two halves of a network** (0.200.49): the key is a field like the name, and the one that lists them has to be able to say both.
bool network_at(uint8_t index, char* ssid, size_t cap, char* pass, size_t pass_cap) {
  load_nets();
  if (ssid == nullptr || cap == 0 || index >= g_nets_count) return false;
  snprintf(ssid, cap, "%s", g_nets[index].ssid);
  if (pass != nullptr && pass_cap > 0) snprintf(pass, pass_cap, "%s", g_nets[index].pass);
  return true;
}

int8_t network_last() {
  load_nets();
  return g_nets_last;
}

// **Saving a network does not erase the others** (0.200.47): the name is the key, that is adding one that is already there
// changes its passphrase and nothing else. **And the list is round**: when it is full, the one that leaves is the oldest that is not
// the one that worked, because the one that works is never lost to give room to a new one (docs/50).
int8_t network_add(const char* ssid, const char* pass) {
  load_nets();
  if (!a_name_that_fits(ssid)) return -1;
  const char* key = (pass != nullptr) ? pass : "";
  int8_t at = find_net(ssid);
  if (at < 0) {
    if (g_nets_count < kNetworksMost) {
      at = static_cast<int8_t>(g_nets_count);
      ++g_nets_count;
    } else {
      at = (g_nets_last == 0) ? 1 : 0;
      log_printf(pal::kLogWarn, "NET", "the list of networks is full: %s takes the place of %s", ssid, g_nets[at].ssid);
    }
    snprintf(g_nets[at].ssid, sizeof(g_nets[at].ssid), "%s", ssid);
  }
  snprintf(g_nets[at].pass, sizeof(g_nets[at].pass), "%s", key);
  return save_nets() ? at : -1;
}

// The pointer, moved to the one that has just answered. It is the whole memory of this list (docs/50).
void network_worked(const char* ssid) {
  load_nets();
  const int8_t at = find_net(ssid);
  if (at < 0) return;
  if (at != g_nets_last) {
    g_nets_last = at;
    if (save_nets()) {
      log_printf(pal::kLogInfo, "NET", "the next round starts at %s", ssid);
    }
  }
}

// **One network, or all of them** (docs/30): a name forgets that one and the pointer moves to another if it was the one; no name forgets
// the list and the radio's own copy of it, which is what `wifi forget` has always done.
bool network_forget(const char* ssid) {
  load_nets();
  if (ssid == nullptr || ssid[0] == '\0') {
    if (g_nets_count == 0) return false;
    g_nets_count = 0;
    g_nets_last = -1;
    return save_nets();
  }
  const int8_t at = find_net(ssid);
  if (at < 0) return false;
  for (uint8_t i = static_cast<uint8_t>(at); i + 1 < g_nets_count; ++i) g_nets[i] = g_nets[i + 1];
  --g_nets_count;
  if (g_nets_last == at) {
    g_nets_last = -1;
  } else if (g_nets_last > at) {
    --g_nets_last;
  }
  return save_nets();
}

bool stored_ssid(char* out, size_t cap) {
  if (g_net == nullptr) return false;
  return g_net->wifi_stored_ssid(out, cap);
}

bool scan_record(uint32_t index, char* ssid, size_t cap, int32_t& rssi) {
  if (g_net == nullptr) return false;
  return g_net->wifi_scan_record(index, ssid, cap, rssi);
}

// Every one of these only **asks**: it goes into the queue and the answer arrives
// in `poll()` through whoever is waiting (docs/30).
bool connect(const char* ssid, const char* pass, uint32_t timeout_ms) {
  if (ssid == nullptr || ssid[0] == '\0') return false;
  Request request = make(kReqConnect, timeout_ms, false);
  snprintf(request.ssid, sizeof(request.ssid), "%s", ssid);
  snprintf(request.pass, sizeof(request.pass), "%s", (pass != nullptr) ? pass : "");
  return push(request);
}

bool connect_stored(uint32_t timeout_ms) {
  return push(make(kReqConnectStored, timeout_ms, false));
}

// `wifi connect <ssid>`: the same round, begun at the one a person named (docs/50).
bool connect_named(const char* ssid, uint32_t timeout_ms) {
  if (ssid == nullptr || ssid[0] == '\0') return connect_stored(timeout_ms);
  Request request = make(kReqConnectStored, timeout_ms, false);
  snprintf(request.ssid, sizeof(request.ssid), "%s", ssid);
  return push(request);
}

bool scan_start(uint32_t timeout_ms) { return push(make(kReqScan, timeout_ms, false)); }

bool add_network(const char* ssid, const char* pass, uint32_t timeout_ms) {
  if (ssid == nullptr || ssid[0] == '\0') return false;
  Request request = make(kReqAdd, timeout_ms, false);
  snprintf(request.ssid, sizeof(request.ssid), "%s", ssid);
  snprintf(request.pass, sizeof(request.pass), "%s", (pass != nullptr) ? pass : "");
  return push(request);
}

bool forget() { return push(make(kReqForget, 0, false)); }

// One network, or all of them with an empty name (docs/30).
bool forget_named(const char* ssid) {
  Request request = make(kReqForget, 0, false);
  if (ssid != nullptr) snprintf(request.ssid, sizeof(request.ssid), "%s", ssid);
  return push(request);
}

// The clock is set from a server on the network. It does not keep the radio on:
// the answer is a time, not a connection (docs/60, docs/75).
bool is_up() { return (g_net != nullptr) && (g_net->wifi_state() == hal::NetState::kUp); }

bool ntp(const char* server, uint32_t timeout_ms) {
  // Without a network a time server answers nothing, and the person would watch a
  // command that waits for a deadline it cannot meet: it is refused at once and
  // the shell says why (measured on the board, 31/10).
  Request request = make(kReqNtp, timeout_ms, true);
  if (server != nullptr) snprintf(request.server, sizeof(request.server), "%s", server);
  return push(request);
}

// A page is a task of the queue like the time: it gets on the network with what the
// board has stored, downloads, answers and lets go (docs/30, docs/75).
// **One page at a time**: the answer of a page is a buffer the board lends, a status and the path of
// the file it may have gone to, and a second page in the queue would take them from the first
// (docs/30, docs/75).
bool page_pending() {
  if (g_phase != kIdle && g_current.kind == kReqHttp) return true;
  // **And the ones waiting in the list** (0.197.0): the queue is a list of blocks now, so the walk is the list and not eight indices.
  for (const Queued* node = g_front; node != nullptr; node = node->next) {
    if (node->request.kind == kReqHttp) return true;
  }
  return false;
}

// The place a page is written to, resolved before the request starts: the unit and the path inside
// it, or nothing when the mount is not there or is not writable (docs/70).
bool resolve_sink(const char* path, hal::IStorage*& storage, char* rel, size_t cap) {
  if (path == nullptr || path[0] == '\0') return false;
  if (!vfs::resolve(path, storage, rel, cap)) return false;
  return vfs::is_writable(path);
}

// The three shapes of a page are one request (docs/30): in memory, in memory **and then a file** when
// it does not fit, or straight to the file with `max_bytes` at zero. `person` says who is asking, because
// a page is a write and a write has a policy (docs/70).
luabind::NetRefuse http_request(const char* url, uint32_t max_bytes, const char* spill_path,
                                uint32_t timeout_ms, bool person, bool post, const char* cert_pem,
                                bool insecure, bool with_body = false) {
  if (g_net == nullptr) return luabind::NetRefuse::kNoRadio;
  if (url == nullptr || url[0] == '\0') return luabind::NetRefuse::kInval;
  if (max_bytes == 0 && spill_path == nullptr) return luabind::NetRefuse::kInval;
  if (strlen(url) >= kNetUrlCap) return luabind::NetRefuse::kTooBig;
  // **The expected certificate lives in a slot and not in the queue** (1.1.7, docs/47): the pages are one at a time —another one is
  // refused with `E_BUSY` a few lines below—, that is one is enough, and a thousand bytes per queue node would be a thousand bytes
  // for every request that does not want them (docs/75). What does not fit is said and not cut: half a certificate verifies nothing.
  if (cert_pem != nullptr && strlen(cert_pem) >= kNetCertCap) return luabind::NetRefuse::kTooBig;
  hal::IStorage* storage = nullptr;
  char rel[kSinkPathCap] = {0};
  // **The page lands where the caller could write a file**: the door and the ground of docs/70 are the
  // filesystem's, and a download that answered to a different rule would be a hole in them
  // (docs/30, docs/70).
  char place[kSinkPathCap] = {0};
  if (spill_path != nullptr) {
    // The path as the filesystem sees it, then whether the drive is there —a mount that is not is a place
    // that does not exist and not a permission problem—, then the policy, and the directories on the way
    // (docs/30, docs/70).
    if (!app_path(spill_path, place, sizeof(place))) return luabind::NetRefuse::kInval;
    if (!resolve_sink(place, storage, rel, sizeof(rel))) return luabind::NetRefuse::kNoVolume;
    luabind::FsError fs_err = luabind::FsError::kOk;
    if (!write_allowed(place, person, fs_err)) return luabind::NetRefuse::kInval;
    if (!app_make_way(place)) return luabind::NetRefuse::kNoVolume;
  }
  // **Who has the radio is said on the line** (0.200.60): `E_BUSY` alone does not say whether the radio is doing a round of connection, a
  // scan or another page, and the line of that moment is what the owner needs to know why his app does not
  // download anything (docs/30, docs/50).
  if (page_pending()) {
    log_printf(pal::kLogWarn, "NET", "a page was refused: %s", busy_with());
    return luabind::NetRefuse::kBusy;
  }
  Request request = make(kReqHttp, timeout_ms, true);
  snprintf(request.url, sizeof(request.url), "%s", url);
  request.max_bytes = max_bytes;
  request.post = post;
  request.post_payload = post && with_body;
  request.insecure = insecure;
  request.sink = storage;
  if (storage != nullptr) snprintf(request.sink_rel, sizeof(request.sink_rel), "%s", rel);
  if (!push(request)) {
    log_printf(pal::kLogWarn, "NET", "a page found the radio %s", busy_with());
    return luabind::NetRefuse::kBusy;
  }
  snprintf(g_cert_pem, sizeof g_cert_pem, "%s", (cert_pem != nullptr) ? cert_pem : "");
  // The answer of this page, and not the one of the page before: a page is one at a time.
  g_http_saved = false;
  g_http_saved_path[0] = '\0';
  if (spill_path != nullptr) snprintf(g_http_saved_path, sizeof(g_http_saved_path), "%s", place);
  return luabind::NetRefuse::kOk;
}

luabind::NetRefuse http_get(const char* url, uint32_t max_bytes, uint32_t timeout_ms, const char* cert_pem,
                            bool insecure) {
  return http_request(url, max_bytes, nullptr, timeout_ms, true, false, cert_pem, insecure);
}

// The prompt has no certificate either (docs/30).
luabind::NetRefuse http_get(const char* url, uint32_t max_bytes, uint32_t timeout_ms) {
  return http_get(url, max_bytes, timeout_ms, nullptr, false);
}

luabind::NetRefuse http_get_spill(const char* url, uint32_t max_bytes, const char* spill_path,
                                  uint32_t timeout_ms, const char* cert_pem, bool insecure) {
  return http_request(url, max_bytes, spill_path, timeout_ms, true, false, cert_pem, insecure);
}

luabind::NetRefuse http_get_spill(const char* url, uint32_t max_bytes, const char* spill_path,
                                  uint32_t timeout_ms) {
  return http_get_spill(url, max_bytes, spill_path, timeout_ms, nullptr, false);
}

luabind::NetRefuse http_download(const char* url, const char* path, uint32_t timeout_ms, const char* cert_pem,
                                 bool insecure) {
  return http_request(url, 0, path, timeout_ms, true, false, cert_pem, insecure);
}

// The command of the prompt fixes no certificate and has to know nothing about it: the authorities of the build, as always (docs/30).
luabind::NetRefuse http_download(const char* url, const char* path, uint32_t timeout_ms) {
  return http_download(url, path, timeout_ms, nullptr, false);
}

// **One order, which is a POST with no body** (0.199.3, the owner, with the `405` of Jellyfin in the log: *«This system cannot POST:
// the command did not go»*): the same path as a page, with the verb changed and a bit of body to receive the code —an
// order answers `204` and what matters is the number— (docs/30).
luabind::NetRefuse http_post(const char* url, uint32_t timeout_ms, bool person) {
  return http_request(url, 512, nullptr, timeout_ms, person, true, nullptr, false);
}

// **A POST with a body and its headers** (26/12/2026): the body is copied into the kernel's own buffer and the headers
// with it, because the block of the queue is given back before the board is asked (docs/30, docs/75). What does not fit is
// said with `E_TOOBIG` and never cut: half a JSON is a request the server cannot read.
luabind::NetRefuse http_send(const char* url, const char* body, uint32_t body_len, const char* const* header_names,
                             const char* const* header_values, uint8_t header_count, uint32_t max_bytes,
                             uint32_t timeout_ms) {
  if (body_len > kHttpPostCap) return luabind::NetRefuse::kTooBig;
  if (header_count > kHttpHeaders) return luabind::NetRefuse::kTooBig;
  for (uint8_t i = 0; i < header_count; ++i) {
    const char* name = (header_names != nullptr) ? header_names[i] : nullptr;
    const char* value = (header_values != nullptr) ? header_values[i] : nullptr;
    if (name == nullptr || name[0] == '\0' || value == nullptr) return luabind::NetRefuse::kInval;
    if (strlen(name) >= kHttpHeaderNameCap || strlen(value) >= kHttpHeaderValueCap) return luabind::NetRefuse::kTooBig;
  }
  // **The page is asked before the slots are written** (28/12/2026): a page refused for a busy radio must not erase
  // the body and the headers of the one that is already in the queue (docs/30).
  if (g_net == nullptr) return luabind::NetRefuse::kNoRadio;
  if (page_pending()) return luabind::NetRefuse::kBusy;
  // **The body and the headers before the page**, so a page refused is a page that left them behind all the same: they
  // are written only when the request goes in, and a page is one at a time (docs/30).
  g_post_len = 0;
  g_header_count = 0;
  if (body != nullptr && body_len > 0) {
    memcpy(g_post_body, body, body_len);
    g_post_body[body_len] = '\0';
    g_post_len = body_len;
  }
  for (uint8_t i = 0; i < header_count; ++i) {
    snprintf(g_header_name[i], sizeof(g_header_name[i]), "%s", header_names[i]);
    snprintf(g_header_value[i], sizeof(g_header_value[i]), "%s", header_values[i]);
  }
  g_header_count = header_count;
  const luabind::NetRefuse refused = http_request(url, max_bytes, nullptr, timeout_ms, false, true, nullptr, false, true);
  if (refused != luabind::NetRefuse::kOk) {
    g_post_len = 0;
    g_header_count = 0;
  }
  return refused;
}

// The same for an app, which writes where `fs.write` lets it and nowhere else (docs/70). It is not in the
// header because the only caller is the interpreter, through the operations installed below.
luabind::NetRefuse download_from_app(const char* url, const char* path, uint32_t timeout_ms, const char* cert_pem,
                                     bool insecure) {
  return http_request(url, 0, path, timeout_ms, false, false, cert_pem, insecure);
}

// **And the order of an app** (0.199.3): the same POST, asked by the interpreter, that is what answers it is the promise of
// the app and not anybody's console (docs/30).
luabind::NetRefuse http_post_app(const char* url, uint32_t timeout_ms) {
  return http_post(url, timeout_ms, false);
}

bool http_saved() { return g_http_saved; }

const char* http_saved_path() { return g_http_saved_path; }

int http_status() { return g_http_status; }

const char* http_body(uint32_t& len) {
  len = g_http_body_len;
  return g_http_body;
}

uint32_t http_url_cap() { return kNetUrlCap; }

bool provisioned() { return is_provisioned(); }

// What an app gets: the transport the maker of the chip recommends, because a
// phone that is provisioning a board has no reason to leave its own network
// (docs/50).
static bool provision_ble(const char* pop, const char* service_name, uint32_t timeout_ms) {
  (void)service_name;
  Request request = make(kReqProvision, timeout_ms, false);
  request.transport = hal::ProvTransport::kBle;
  if (pop != nullptr) snprintf(request.pop, sizeof(request.pop), "%s", pop);
  return push(request);
}

bool provision(const char* pop, const char* service_name, hal::ProvTransport transport,
                uint32_t timeout_ms) {
  (void)service_name;
  Request request = make(kReqProvision, timeout_ms, false);
  request.transport = transport;
  if (pop != nullptr) snprintf(request.pop, sizeof(request.pop), "%s", pop);
  return push(request);
}

void boot(hal::IPlatform& platform) {
  g_net = platform.net();
  g_clock = platform.clock();
  g_caps = platform.caps().bits;
  g_phase = kIdle;
  g_deadline_ms = 0;
  // **The list is read again from this board** (0.200.47): the store is read once and kept, and a kernel that starts
  // again over the same object —the tests— would inherit the list of the previous run, which is what makes a test say
  // what the one before said (docs/50, docs/85).
  g_nets_loaded = false;
  g_nets_count = 0;
  g_nets_last = -1;
  g_round_open = false;
  g_round_at = -1;
  g_round_seen = 0;

  luabind::NetOps ops = {};
  ops.connect = &connect;
  ops.connect_stored = &connect_stored;
  ops.provision = &provision_ble;
  ops.provisioned = &is_provisioned;
  ops.add_network = &add_network;
  ops.scan_start = &scan_start;
  ops.stored_ssid = &stored_ssid;
  ops.scan_record = &scan_record;
  ops.forget = &forget;
  // **The list, for the wifi app** (0.200.56): the names it shows and the one that worked last, and what takes one out of the list and
  // out of the driver's copy (`forget_named`, which is the path of `wifi forget <name>`) (docs/30, docs/50).
  ops.known_count = &network_count;
  ops.known_at = &network_at;
  ops.known_last = &network_last;
  ops.forget_named = &forget_named;
  ops.ntp_start = &ntp;
  ops.http_get = &http_get;
  ops.http_post = &http_post_app;
  ops.http_send = &http_send;
  ops.download = &download_from_app;
  ops.cancel = &cancel;
  ops.disconnect = &drop;
  ops.state = &state_code;
  ops.features = &features;
  // **Where the board is and with what signal** (1.1.0, docs/47): what the camera publishes when the mDNS does not arrive.
  ops.ip = &ip_address;
  ops.rssi = &signal;
  luabind::set_net_ops(ops);

  // **And the radio, if the person left it on** (0.190.221): the switch of the card saves the word in `cfg/wifi`, and that is what
  // turns it on again when the board boots —the same as `cfg bt` does with the keyboard—. If the radio does not come up, the word is not left
  // saying something that is not true: the switch goes back to off and the log says why (docs/30, docs/50).
  if (cfg::wifi_on() && !radio_on()) {
    cfg::set_wifi_on(false);
    log_printf(pal::kLogWarn, "WIFI", "the radio was left on and it did not come up, so the switch is off again");
  }
}

bool available() { return g_net != nullptr; }

uint8_t state() { return state_code(); }

const char* state_name() {
  if (g_net == nullptr) return "no radio";
  switch (g_net->wifi_state()) {
    case hal::NetState::kOff:
      return "off";
    case hal::NetState::kConnecting:
      return "connecting";
    case hal::NetState::kUp:
      return "up";
    case hal::NetState::kFailed:
      return "failed";
  }
  return "?";
}

void cancel_public() { cancel(); }

void stop() { stop_all(); }

// **The switch of the radio** (0.190.221): `stop_all` first, because a job that is being done over a radio that is switched off is a job
// that would be left waiting for an answer that will not come (docs/30, docs/50).
bool radio_on() {
  if (g_net == nullptr) return false;
  // **The key of the panel rules** (1.0.16): with the firewall closed the radio does not come up even by hand; the one that opens the door is `cfg::set_wifi_on`, which
  // saves the word before calling this (docs/30, docs/50).
  if (!cfg::wifi_on()) {
    log_printf(pal::kLogInfo, "NET", "the wifi key of the panel is off, and the radio stays down");
    return false;
  }
  const bool up = g_net->wifi_radio_on();
  // **And the question is written down**: a radio that somebody has turned on by hand is not a radio that a job brought up and may switch off
  // again, and the quiet window has to know it (docs/30, docs/50).
  if (up) g_asked_by_a_person = true;
  if (up) {
    log_printf(pal::kLogInfo, "NET", "the switch: the radio is on");
  } else {
    // **And the why, in the driver's number when it has one** (0.197.0): the same reason that decides the three retries.
    const int32_t why = g_net->wifi_last_reason();
    log_printf(pal::kLogWarn, "NET", "the switch: the radio did not come up%s (%s)",
               (why != 0) ? " because the driver said" : "", (why != 0) ? g_net->last_error() : "no reason given");
    if (why != 0) log_printf(pal::kLogWarn, "NET", "the driver's number is %d", static_cast<int>(why));
    // **And if what it was missing was memory, a silent restart is asked for** (0.200.70, the owner: *«If when turning on bluetooth or wifi the
    // system is left with no memory ... Let the desired radio be started again»*): the driver tells `ESP_ERR_NO_MEM`
    // from any other no, and this side is the one that can restart the board —but not from in here, because there may be the turn of a
    // page half done—, that is what is done is to leave it said for the turn (docs/30, docs/50, docs/75).
    if (g_net->last_refusal_was_memory()) {
      power::ask_for_a_silent_restart(power::Radio::kWifi);
      log_printf(pal::kLogWarn, "NET", "what it was missing is memory: the board is asked to start again and try once more");
    }
  }
  return up;
}

bool radio_off() {
  if (g_net == nullptr) return false;
  g_asked_by_a_person = false;
  stop_all();
  const bool down = g_net->wifi_radio_off();
  log_printf(pal::kLogInfo, "NET", "the switch: the radio %s", down ? "is off" : "would not go off");
  return down;
}

bool radio_is_on() { return g_net != nullptr && g_net->wifi_radio_is_on(); }

bool last_refusal_was_memory() { return g_net != nullptr && g_net->last_refusal_was_memory(); }

void set_done(Done done) { g_pending_done = done; }

bool busy() { return g_phase != kIdle || g_count > 0; }

void set_the_quiet_ms(uint32_t ms) { g_quiet_ms = static_cast<int64_t>(ms); }
uint32_t the_quiet_ms() { return static_cast<uint32_t>(g_quiet_ms); }

// **The two questions of the bar** (0.189.56): the hourglass is lit while the clock is being set from the network and the
// Bluetooth rune while a provisioning is running over that radio. They are asked of the phase that is already there and not
// of a second copy of it (docs/30, docs/50).
bool syncing_clock() { return g_phase == kNtp; }

bool over_bluetooth() { return g_phase == kProvisioning && g_prov_transport == hal::ProvTransport::kBle; }

const char* busy_with() {
  switch (g_phase) {
    case kScanning:
      return "scanning";
    case kConnecting:
      return "connecting";
    case kProvisioning:
      return "provisioning";
    case kNtp:
      return "synchronising the clock";
    case kHttp:
      return "downloading a page";
    default:
      break;
  }
  return (g_count > 0) ? "a queue of requests" : "idle";
}

void poll() {
  if (g_net == nullptr) return;

  // Nothing running: the front of the queue gets its turn, and when the queue is
  // empty the radio is switched off unless what it has is the answer somebody
  // asked for (docs/75).
  if (g_phase == kIdle) start_next();
  if (g_phase == kRefused) {
    const char* why = g_refuse;
    g_refuse = "E_BUSY";
    finish(false, why);
    return;
  }
  if (g_phase == kIdle) {
    // **The radio closes three seconds after the last job, and not on the first empty turn** (0.197.0, the owner: *«Wait some 3 of margin, if it receives no
    // more tasks, close the wifi»*): the margin was in the design from the first day; the code that was there closed at once, and that
    // is what made `wifi connect` disconnect «almost immediately».
    if (!g_radio_on || g_count > 0) {
      g_empty_at_ms = -1;
      return;
    }
    // **And the switch of the person rules** (the owner: *«if the wifi is ON because they have turned it on by hand, you do the task and stop, without
    // closing the wifi»*): a board that was asked to be on the network with `cfg wifi on` is not closed by a job ending —neither by the window,
    // nor ever—, and what the command does is the job and that is it (docs/30, docs/50).
    //
    // **And the question is the switch and not the hardware** (0.197.8, the owner: *«And the wifi does not switch off!!!»*): that is what `radio_is_on()` said,
    // which is the HAL answering «is the radio on?» — and the radio is on precisely because we have brought it up to do the job.
    // That is the answer was always yes, the counter restarted on every turn and **the radio was never closed**. What
    // «the person has turned it on» means is the word saved in the card, not a state that the kernel itself has caused (docs/30, docs/50).
    if (cfg::wifi_on() || g_asked_by_a_person) {
      g_empty_at_ms = -1;
      return;
    }
    if (g_empty_at_ms < 0) {
      g_empty_at_ms = now_ms();
      return;
    }
    if (now_ms() - g_empty_at_ms < g_quiet_ms) return;
    log_printf(pal::kLogInfo, "NET", "the radio goes down: the queue has been empty for %d ms",
               static_cast<int>(now_ms() - g_empty_at_ms));
    g_net->wifi_disconnect();
    g_radio_on = false;
    g_empty_at_ms = -1;
    return;
  }

  if (g_phase == kNtp) {
    int64_t epoch = 0;
    if (g_net->ntp_synced(epoch)) {
      // The clock is the board's, and both bands set it the same way: the real
      // one is set by lwip and the fake one by the emulator, and the kernel only
      // tells the clock what time it is (docs/60).
      if (g_clock != nullptr) g_clock->set_epoch_ms(epoch);
      finish(true, nullptr);
    } else if (now_ms() >= g_deadline_ms) {
      finish(false, "E_TIMEOUT");
    }
    return;
  }

  if (g_phase == kScanning) {
    if (g_net->wifi_scan_done()) {
      finish(true, nullptr, g_net->wifi_scan_count());
    } else if (now_ms() >= g_deadline_ms) {
      finish(false, "E_TIMEOUT");
    }
    return;
  }

  // The page: the board downloads it in a task of its own and answers here, so a
  // slow server costs the prompt nothing (docs/30).
  if (g_phase == kHttp) {
    const uint32_t op = g_http_op;
    bool done = false;
    hal::HttpResult result;
    if (!g_net->http_poll(op, done, result)) {
      g_http_op = 0;
      g_net->http_release(op);
      finish(false, "E_HTTP");
      return;
    }
    if (!done) {
      if (now_ms() >= g_deadline_ms) {
        // Nobody is going to want this page: the buffers go back as soon as the
        // board's task notices (docs/75).
        g_http_op = 0;
        g_net->http_release(op);
        finish(false, "E_TIMEOUT");
      }
      return;
    }
    g_http_status = result.status;
    g_http_body = result.body;
    g_http_body_len = result.body_len;
    g_http_saved = result.saved;
    snprintf(g_http_note, sizeof(g_http_note), "%s", result.note);
    const char* code = nullptr;
    switch (result.error) {
      case hal::HttpError::kNone:
        break;
      case hal::HttpError::kTls:
        code = "E_TLS";
        break;
      case hal::HttpError::kTooBig:
        code = "E_TOOBIG";
        break;
      case hal::HttpError::kNoMemory:
        code = "E_NOSPC";
        break;
      case hal::HttpError::kStorage:
        code = "E_IO";
        break;
      default:
        code = "E_HTTP";
        break;
    }
    // The waiter reads the page inside this call: the shell prints it and the
    // interpreter copies it into a string. `finish()` gives the buffer back right
    // after that, so it is not released here.
    finish(code == nullptr, code);
    return;
  }

  // Provisioning first: when the credentials are in, the board connects with
  // what it stored, and the same promise is kept until the station is up.
  if (g_phase == kProvisioning) {
    const hal::ProvState prov = g_net->prov_state();
    if (prov == hal::ProvState::kFailed) {
      g_net->prov_stop();
      finish(false, "E_NONET");
      return;
    }
    if (prov == hal::ProvState::kDone) {
      // **The key of the phone could be read** (0.200.48, the owner: *«can we not get the key during provisioning?»*): the
      // provisioning manager hands the pair to the driver and not to us, that is it is asked to the driver and the network enters
      // the list like any other —and the round begins with it, which is the one the phone has just given (docs/50).
      const int8_t taken = take_the_driver_pair();
      if (taken >= 0) {
        g_deadline_ms = now_ms() + kProvConnectMs;
        if (!begin_a_round(taken)) {
          finish(false, "E_NONET");
          return;
        }
        return;
      }
      if (!g_net->wifi_start_stored()) {
        finish(false, "E_NONET");
        return;
      }
      // The credentials are in, so what is left is an association like any other
      // and it gets a normal deadline. The provisioning deadline is for a person
      // with a phone in their hand; keeping it here froze the prompt for three
      // minutes when the association did not come up (measured on the board,
      // 31/10).
      g_deadline_ms = now_ms() + kProvConnectMs;
      g_phase = kConnecting;
    } else if (now_ms() >= g_deadline_ms) {
      g_net->prov_stop();
      finish(false, "E_TIMEOUT");
      return;
    } else {
      return;
    }
  }

  const hal::NetState state = g_net->wifi_state();
  if (state == hal::NetState::kUp) {
    // **The one that answers is the one that rules** (0.200.47): the pointer moves here and not when the connection is asked for, because what the system
    // has to remember is the one that worked and not the one that was tried. And the driver has the copy, which is what makes
    // `wifi_start_stored` —the usual door— still tell the truth (docs/30, docs/50).
    if (g_round_open) {
      network_worked(g_round_ssid);
      char driver_ssid[33] = {0};
      if (!g_net->wifi_stored_ssid(driver_ssid, sizeof(driver_ssid)) || strcmp(driver_ssid, g_round_ssid) != 0) {
        g_net->wifi_store(g_round_ssid, g_round_pass);
      }
      g_round_open = false;
    }
    finish(true, nullptr);
    return;
  }
  if (state == hal::NetState::kFailed) {
    // **An attempt that fails is retried, and three times** (0.197.0, the owner: *«If the last one failed it is not cancelled, it retries 3 times and if not
    // then it goes back»*): a radio that did not associate is worth another try —the AP may have taken long, or the channel may have
    // changed—, and `wifi_start_stored` begins again because the band of the chip has already marked the attempt as finished.
    //
    // **What is not retried is a bad password**: `15` is `AUTH_FAIL` and `204` a handshake that does not end, and three times the same
    // number are forty seconds of waiting for an answer that is already known. What is: `201` (`NO_AP_FOUND`) may be a router that
    // is just being switched on, and that is why it is tried (docs/30, docs/50).
    const int32_t why_dropped = g_net->wifi_last_reason();
    // **A network of the list is tried a single time** (0.200.47, the owner: *«let it be gone over a single time on each attempt»*): what
    // before was three attempts with the same network is now one round over the list, which is what gives a chance to each
    // network instead of three to the one that may not be there (docs/30, docs/50).
    if (g_round_open) {
      log_printf(pal::kLogWarn, "NET", "%s did not answer (%d), and the round goes on", g_round_ssid,
                 static_cast<int>(why_dropped));
      if (advance_the_round()) return;
      finish(false, "E_NONET");
      return;
    }
    const bool worth_a_retry = (why_dropped != 15) && (why_dropped != 204);
    if (worth_a_retry && g_attempts + 1 < kAttempts) {
      ++g_attempts;
      if (g_net->wifi_start_stored()) {
        log_printf(pal::kLogWarn, "WIFI", "the association failed (%d): attempt %u of %u", static_cast<int>(why_dropped),
                   static_cast<unsigned>(g_attempts + 1), static_cast<unsigned>(kAttempts));
        return;
      }
    }
    finish(false, "E_NONET");
    return;
  }
  if (now_ms() >= g_deadline_ms) {
    // The attempt is dropped, not left running: an association that nobody waits
    // for would keep the radio on for nothing (docs/75).
    g_net->wifi_disconnect();
    // **And the one that has not answered in time also passes its turn** (0.200.47): a list where the first one never answers is a list
    // that would never reach the second (docs/30, docs/50).
    if (g_round_open) {
      log_printf(pal::kLogWarn, "NET", "%s took too long, and the round goes on", g_round_ssid);
      if (advance_the_round()) return;
    }
    finish(false, "E_TIMEOUT");
  }
}

}  // namespace net
}  // namespace kernel
