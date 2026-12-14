// **The web service of the board** (1.1.0): `esp_https_server` on 443 with a certificate **the board makes itself** on the first
// start, and a second server on 80 that only answers 301 towards https (docs/47).
//
// **Why the certificate is the board's and not the firmware's**: a certificate shared by all the devices of this system is
// a private key that everybody has, and what it protects —that the photo of a house does not travel in the clear— it would not protect at all. What
// is done is an **EC P-256**, which on an ESP32 takes a second and a half and not two minutes like an RSA; it is saved in PEM on the disk of the
// board and its SHA-256 fingerprint comes out on the console so that a person can compare it the first time (docs/47, docs/75).
#if defined(LUNOK_WEB) && LUNOK_WEB

#include "esp32/web.h"

#include <string.h>

#include <esp_http_server.h>
#include <esp_https_server.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <lwip/sockets.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/oid.h>
#include <mbedtls/pem.h>
#include <mbedtls/ecp.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/x509_csr.h>

#include <cstdio>
#include <cstdlib>

#include "hal/log.h"

namespace hal {
namespace {

// **The path inside the volume, without the slash in front** (docs/70): `IStorage::open` receives what is left after the
// mount (`/cfg/web.crt` → `cfg/web.crt`), and the mount is `"/littlefs"` with the slash —without it `storage()` answers
// nullptr and the certificate would be remade on every start, which is what happened before this comment.
const char* const kCertPath = "cfg/web.crt";
const char* const kKeyPath = "cfg/web.key";
const size_t kCertMost = 2048;
const size_t kKeyMost = 1024;
const char kBoundary[] = "lunokframe";

char g_cert[kCertMost] = {0};
char g_key[kKeyMost] = {0};
char g_fingerprint[96] = {0};
bool g_secure = false;
httpd_handle_t g_server = nullptr;
httpd_handle_t g_plain = nullptr;
uint16_t g_port = 0;
WebHandler g_handler = nullptr;
void* g_handler_ctx = nullptr;
WebCounters g_counters;

// ---- what is parked waiting for the turn of the app (docs/47) ----

SemaphoreHandle_t g_lot = nullptr;
SemaphoreHandle_t g_answer_ready = nullptr;
WebPending g_pending;
bool g_parked = false;
bool g_taken = false;
bool g_answered = false;
WebReply g_answer;
char g_answer_type[64] = {0};
char g_answer_body[4096] = {0};

bool read_the_volume(const char* path, char* out, size_t cap) {
  IStorage* disk = platform().storage("/littlefs");
  if (disk == nullptr) return false;
  FileSlot slot;
  if (!disk->open(path, OpenMode::kRead, slot)) return false;
  const int32_t got = disk->read(slot, out, static_cast<uint32_t>(cap - 1));
  disk->close(slot);
  if (got <= 0) return false;
  out[got] = '\0';
  return true;
}

bool write_the_volume(const char* path, const char* text, size_t len) {
  IStorage* disk = platform().storage("/littlefs");
  if (disk == nullptr) return false;
  FileSlot slot;
  if (!disk->open(path, OpenMode::kWrite, slot)) return false;
  const int32_t wrote = disk->write(slot, text, static_cast<uint32_t>(len));
  disk->close(slot);
  return wrote == static_cast<int32_t>(len);
}

// **The fingerprint of the certificate, always of the DER** (docs/47): it is the number a person compares with what the browser shows
// or `openssl x509 -fingerprint -sha256`, and it has to be the same before and after restarting the board.
bool the_fingerprint_of(const unsigned char* der, size_t len) {
  if (der == nullptr || len == 0) return false;
  unsigned char digest[32];
  if (mbedtls_sha256(der, len, digest, 0) != 0) return false;
  g_fingerprint[0] = '\0';
  for (size_t i = 0; i < sizeof digest; ++i) {
    const size_t at = strlen(g_fingerprint);
    snprintf(g_fingerprint + at, sizeof g_fingerprint - at, "%s%02X", (i > 0) ? ":" : "", digest[i]);
  }
  return true;
}

// **The IP of the board in four bytes**, for the SAN of the certificate: `inet_pton` over what the radio says (docs/47).
bool the_address_of_the_board(unsigned char out[4]) {
  hal::INet* radio = hal::platform().net();
  if (radio == nullptr) return false;
  char text[24] = {0};
  if (!radio->wifi_ip(text, sizeof text)) return false;
  // **Four numbers and that is it**, without going through the network stack: what this reads is `192.168.1.42`, which is what the radio
  // has written, and a text that is not that is a certificate without an address and not an error (docs/47).
  const char* at = text;
  for (uint32_t i = 0; i < 4; ++i) {
    char* stop = nullptr;
    const long part = strtol(at, &stop, 10);
    if (stop == at || part < 0 || part > 255) return false;
    out[i] = static_cast<unsigned char>(part);
    if (i == 3) {
      if (stop != nullptr && *stop != '\0') return false;
      break;
    }
    if (stop == nullptr || *stop != '.') return false;
    at = stop + 1;
  }
  return true;
}

// **A self-signed certificate, made here** (docs/47): EC P-256, ten years of life and the name of the board inside. The two things
// the board has to know how to do are writing the PEM of the key and the PEM of the work of signing itself.
bool make_a_certificate(const char* name) {
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context drbg;
  mbedtls_pk_context key;
  mbedtls_x509write_cert crt;
  mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_init(&drbg);
  mbedtls_pk_init(&key);
  mbedtls_x509write_crt_init(&crt);
  bool ok = false;
  unsigned char* der = nullptr;
  do {
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, nullptr, 0) != 0) break;
    if (mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) != 0) break;
    if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), mbedtls_ctr_drbg_random, &drbg) != 0) break;
    mbedtls_x509write_crt_set_subject_key(&crt, &key);
    mbedtls_x509write_crt_set_issuer_key(&crt, &key);
    char subject[96];
    snprintf(subject, sizeof subject, "CN=%s,O=lunokOS,C=ES", name);
    if (mbedtls_x509write_crt_set_subject_name(&crt, subject) != 0) break;
    if (mbedtls_x509write_crt_set_issuer_name(&crt, subject) != 0) break;
    mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
    if (mbedtls_x509write_crt_set_validity(&crt, "20240101000000", "20340101000000") != 0) break;
    // **The serial number, and this was the broken certificate** (1.1.1, and the browser showed it): `mbedtls_x509write_crt_der`
    // does not force one and, when there is none, writes an `INTEGER` of length zero, which **is not valid DER**. Firefox, before a
    // certificate badly formed, gives `SEC_ERROR_BAD_DER` and **does not even offer the button to accept the risk**: it looks as if the browser does not
    // want to and what happens is that the certificate is badly written. Eight bytes of the entropy of the chip with the first bit at zero, which is
    // what makes the integer positive (RFC 5280 §4.1.2.2) (docs/47).
    unsigned char serial[8] = {0};
    if (mbedtls_ctr_drbg_random(&drbg, serial, sizeof serial) != 0) break;
    serial[0] = static_cast<unsigned char>(serial[0] & 0x7F);
    if (serial[0] == 0) serial[0] = 1;
    if (mbedtls_x509write_crt_set_serial_raw(&crt, serial, sizeof serial) != 0) break;
    // **And the certificate is a CA of itself** (docs/47): a self-signed one that does not say so is a certificate Firefox does not let
    // even be added to the list of trust, because it cannot sign what it itself is. `CA:TRUE` with depth zero and the key that
    // signs is what `openssl req -x509` does, and it is what allows a person to really accept it.
    mbedtls_x509write_crt_set_basic_constraints(&crt, 1, 0);
    mbedtls_x509write_crt_set_key_usage(&crt,
                                        MBEDTLS_X509_KU_DIGITAL_SIGNATURE | MBEDTLS_X509_KU_KEY_CERT_SIGN);
    // **And nothing of `ext_key_usage`**: mbedTLS wants it as an **OID in DER** and not as the text `"serverAuth"`, and an extension written
    // with the text leaves a certificate that may not parse —so `mbedtls_x509_crt_parse` fails and the server does not start
    // at all—. The `key_usage` above already says that the key only serves to sign, which is what this certificate has to say; the
    // rest of the extensions is polish and not a thing this board needs (docs/47).
    // **The name of the board and its address** (docs/47): the browser compares what you have written in the bar with what is here,
    // so a URL with the IP and a certificate that only says `lunokOS-XXXX.local` is a name mismatch —and one more warning
    // a person has to jump over—. The address can change with the DHCP of the router, and that is why the name is there all the same.
    mbedtls_x509_san_list by_name;
    memset(&by_name, 0, sizeof by_name);
    by_name.node.type = MBEDTLS_X509_SAN_DNS_NAME;
    by_name.node.san.unstructured_name.p = reinterpret_cast<unsigned char*>(const_cast<char*>(name));
    by_name.node.san.unstructured_name.len = strlen(name);
    by_name.next = nullptr;
    // **And the name with `.local`**, which is what people write in the bar when the mDNS announces it: the browser compares what has
    // been asked with this list and `lunokOS-5346` plain does not match `lunokOS-5346.local` (docs/47).
    char local[64];
    snprintf(local, sizeof local, "%s.local", name);
    mbedtls_x509_san_list by_local;
    memset(&by_local, 0, sizeof by_local);
    by_local.node.type = MBEDTLS_X509_SAN_DNS_NAME;
    by_local.node.san.unstructured_name.p = reinterpret_cast<unsigned char*>(local);
    by_local.node.san.unstructured_name.len = strlen(local);
    by_local.next = nullptr;
    by_name.next = &by_local;
    unsigned char address[4] = {0};
    mbedtls_x509_san_list by_address;
    memset(&by_address, 0, sizeof by_address);
    if (the_address_of_the_board(address)) {
      by_address.node.type = MBEDTLS_X509_SAN_IP_ADDRESS;
      by_address.node.san.unstructured_name.p = address;
      by_address.node.san.unstructured_name.len = sizeof address;
      by_address.next = nullptr;
      by_local.next = &by_address;
    }
    mbedtls_x509write_crt_set_subject_alternative_name(&crt, &by_name);
    der = static_cast<unsigned char*>(malloc(kCertMost));
    if (der == nullptr) break;
    const int made = mbedtls_x509write_crt_der(&crt, der, kCertMost, mbedtls_ctr_drbg_random, &drbg);
    if (made < 0) break;
    // The DER comes out at the END of the buffer and the PEM has to be of the whole thing (docs/47).
    unsigned char* from = der + kCertMost - static_cast<size_t>(made);
    size_t written = 0;
    if (mbedtls_pem_write_buffer("-----BEGIN CERTIFICATE-----\n", "-----END CERTIFICATE-----\n", from,
                                 static_cast<size_t>(made), reinterpret_cast<unsigned char*>(g_cert), kCertMost,
                                 &written) != 0) {
      break;
    }
    if (mbedtls_pk_write_key_pem(&key, reinterpret_cast<unsigned char*>(g_key), kKeyMost) != 0) break;
    ok = the_fingerprint_of(from, static_cast<size_t>(made));
  } while (false);
  free(der);
  mbedtls_x509write_crt_free(&crt);
  mbedtls_pk_free(&key);
  mbedtls_ctr_drbg_free(&drbg);
  mbedtls_entropy_free(&entropy);
  return ok;
}

// **Whether the certificate of the disk is the one this version writes** (docs/47). Two things have been learned the hard way and neither of them the
// the mbedTLS reader detects it: without a **serial** the DER is not DER (`nssBadCert`, `SEC_ERROR_BAD_DER`, and the mbedTLS reader
// lets it through all the same), and without the name **`.local`** in the list of names opening `https://lunokOS-XXXX.local/` is a mismatch of
// name even if the key is its own. They are the two things that say which version the certificate is from, and if one is missing it is made
// again by itself.
bool the_certificate_is_the_current_one(const mbedtls_x509_crt& parsed) {
  if (parsed.serial.len == 0) return false;
  // The list carries an empty header and then the names; the addresses are there as four raw bytes and cannot end in `.local`.
  for (const mbedtls_asn1_sequence* one = &parsed.subject_alt_names; one != nullptr; one = one->next) {
    const size_t len = one->buf.len;
    if (one->buf.p != nullptr && len > 6 && memcmp(one->buf.p + len - 6, ".local", 6) == 0) return true;
  }
  return false;
}

// The certificate is the board's and it is made once: the second boot reads it from the disk and does not pay the second.
bool the_certificate(const char* name) {
  if (read_the_volume(kCertPath, g_cert, sizeof g_cert) && read_the_volume(kKeyPath, g_key, sizeof g_key)) {
    // **The same number as the first start** (docs/47): the fingerprint is the one of the **DER** of the certificate, so the one `openssl
    // x509 -fingerprint -sha256` gives. Computing it over the PEM text gave a different number from the one before restarting,
    // because the PEM carries a header and line breaks, and a person would have seen the fingerprint of their own board change.
    mbedtls_x509_crt parsed;
    mbedtls_x509_crt_init(&parsed);
    const int read = mbedtls_x509_crt_parse(&parsed, reinterpret_cast<const unsigned char*>(g_cert), strlen(g_cert) + 1);
    const bool keep_it = (read == 0) && the_certificate_is_the_current_one(parsed);
    if (keep_it) {
      (void)the_fingerprint_of(parsed.raw.p, parsed.raw.len);
      mbedtls_x509_crt_free(&parsed);
      return true;
    }
    mbedtls_x509_crt_free(&parsed);
    // What is not done is to drag it along: a new one is made and written over the two files, so the board fixes
    // itself without anybody having to erase anything.
    logf(pal::kLogWarn, "WEB", "the certificate on the disk is not one a browser can be told to accept: a new one is made");
  }
  if (!make_a_certificate(name)) {
    logf(pal::kLogWarn, "WEB", "the certificate was not made");
    return false;
  }
  if (!write_the_volume(kCertPath, g_cert, strlen(g_cert)) || !write_the_volume(kKeyPath, g_key, strlen(g_key))) {
    logf(pal::kLogWarn, "WEB", "the certificate of this board was not kept on the disk");
  }
  logf(pal::kLogInfo, "WEB", "a certificate was made for this board: %s", g_fingerprint);
  return true;
}

// ---- the request and the response ----

void who_is_there(httpd_req_t* req, char* out, size_t cap) {
  out[0] = '\0';
  const int fd = httpd_req_to_sockfd(req);
  if (fd < 0) return;
  struct sockaddr_in from;
  socklen_t len = sizeof from;
  if (getpeername(fd, reinterpret_cast<sockaddr*>(&from), &len) != 0) return;
  inet_ntoa_r(from.sin_addr, out, static_cast<int>(cap));
}

class EspStream : public WebStream {
 public:
  explicit EspStream(httpd_req_t* req) : req_(req) {}

  bool send(const void* data, size_t len) override {
    return httpd_resp_send_chunk(req_, static_cast<const char*>(data), static_cast<ssize_t>(len)) == ESP_OK;
  }

  bool send_part(const void* data, size_t len) override {
    char head[128];
    const int written = snprintf(head, sizeof head, "\r\n--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                                 kBoundary, static_cast<unsigned>(len));
    if (written <= 0) return false;
    if (!send(head, static_cast<size_t>(written))) return false;
    return send(data, len);
  }

 private:
  httpd_req_t* req_;
};

esp_err_t the_answer(httpd_req_t* req) {
  ++g_counters.requests;
  // The URI comes with the query inside it and the porter of the kernel wants them apart (docs/47).
  char uri[512];
  snprintf(uri, sizeof uri, "%.511s", req->uri);
  char path[512];
  char query[320];
  path[0] = '\0';
  query[0] = '\0';
  char* mark = strchr(uri, '?');
  if (mark == nullptr) {
    snprintf(path, sizeof path, "%.511s", uri);
  } else {
    *mark = '\0';
    snprintf(path, sizeof path, "%.511s", uri);
    snprintf(query, sizeof query, "%s", mark + 1);
  }
  WebRequest request;
  request.method = (req->method == HTTP_POST) ? "POST" : ((req->method == HTTP_GET) ? "GET" : "OTHER");
  request.path = path;
  request.query = query;
  char client[16];
  who_is_there(req, client, sizeof client);
  request.client = client;

  WebReply reply;
  if (g_handler == nullptr || !g_handler(request, reply, g_handler_ctx)) {
    httpd_resp_set_status(req, "404 Not Found");
    httpd_resp_set_type(req, "application/json");
    const char* why = "{\"error\":\"E_PATH\",\"message\":\"there is no page at that path\"}";
    return httpd_resp_send(req, why, static_cast<ssize_t>(strlen(why)));
  }
  if (reply.status == 401) ++g_counters.refused;
  char status[40];
  const char* word = (reply.status < 300) ? "OK" : "Error";
  snprintf(status, sizeof status, "%d %.20s", reply.status, word);
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, (reply.type != nullptr) ? reply.type : "text/plain");
  if (reply.filename != nullptr) {
    char disposition[128];
    snprintf(disposition, sizeof disposition, "inline; filename=\"%s\"", reply.filename);
    httpd_resp_set_hdr(req, "Content-Disposition", disposition);
  }
  if (reply.header_name != nullptr && reply.header_value != nullptr) {
    httpd_resp_set_hdr(req, reply.header_name, reply.header_value);
  }
  if (reply.stream != nullptr) {
    EspStream out(req);
    const bool ok = reply.stream(out, reply.stream_ctx);
    // The last empty chunk is what closes a stream, and it is not optional (docs/47).
    httpd_resp_send_chunk(req, nullptr, 0);
    g_counters.bytes_out += reply.len;
    return ok ? ESP_OK : ESP_FAIL;
  }
  g_counters.bytes_out += reply.len;
  if (reply.body == nullptr || reply.len == 0) return httpd_resp_send(req, "", 0);
  return httpd_resp_send(req, reply.body, static_cast<ssize_t>(reply.len));
}

esp_err_t the_hostile_answer(httpd_req_t* req) {
  // **Nothing else in the clear** (docs/47): the only thing port 80 is allowed to say is where the door is. No key, no page.
  // **Where the real door is**: the name the client has asked for, from the `Host` header, because a redirection to a name that
  // is not its own takes the browser to a place that does not exist (docs/47).
  char asked[64] = {0};
  size_t len = sizeof asked;
  if (httpd_req_get_hdr_value_str(req, "Host", asked, len) != ESP_OK) asked[0] = '\0';
  char where[96];
  snprintf(where, sizeof where, "https://%s", (asked[0] != '\0') ? asked : "this board");
  httpd_resp_set_status(req, "301 Moved Permanently");
  httpd_resp_set_hdr(req, "Location", where);
  return httpd_resp_send(req, "", 0);
}

// ---- the pumping: the request of a page of the app waits for its turn (docs/30, docs/47) ----

bool the_park(const WebRequest& req, WebReply& reply, uint32_t timeout_ms) {
  if (g_lot == nullptr) return false;
  if (xSemaphoreTake(g_lot, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) return false;
  snprintf(g_pending.method, sizeof g_pending.method, "%s", req.method);
  snprintf(g_pending.path, sizeof g_pending.path, "%s", req.path);
  snprintf(g_pending.query, sizeof g_pending.query, "%s", req.query);
  snprintf(g_pending.client, sizeof g_pending.client, "%s", req.client);
  g_parked = true;
  g_taken = false;
  g_answered = false;
  if (xSemaphoreTake(g_answer_ready, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
    g_parked = false;
    xSemaphoreGive(g_lot);
    ++g_counters.timeouts;
    return false;
  }
  reply.status = g_answer.status;
  reply.type = g_answer_type;
  reply.body = g_answer_body;
  reply.len = g_answer.len;
  g_parked = false;
  xSemaphoreGive(g_lot);
  return true;
}

class Esp32Web : public IWebServer {
 public:
  bool web_present() const override { return true; }
  bool web_secure() const override { return true; }
  bool web_is_on() const override { return g_server != nullptr; }
  uint16_t web_port() const override { return g_port; }
  const char* web_fingerprint() const override { return g_fingerprint; }
  void web_set_handler(WebHandler fn, void* ctx) override {
    g_handler = fn;
    g_handler_ctx = ctx;
  }

  bool web_start(uint16_t port) override {
    if (g_server != nullptr) return true;
    char name[32] = {0};
    board_name(name, sizeof name);
    if (!the_certificate(name)) return false;
    if (g_lot == nullptr) {
      g_lot = xSemaphoreCreateBinary();
      g_answer_ready = xSemaphoreCreateBinary();
      if (g_lot == nullptr || g_answer_ready == nullptr) return false;
      xSemaphoreGive(g_lot);
    }
    httpd_ssl_config_t secure = HTTPD_SSL_CONFIG_DEFAULT();
    secure.servercert = reinterpret_cast<const uint8_t*>(g_cert);
    secure.servercert_len = strlen(g_cert) + 1;
    secure.prvtkey_pem = reinterpret_cast<const uint8_t*>(g_key);
    secure.prvtkey_len = strlen(g_key) + 1;
    secure.port_secure = port;
    // **This is what made everything a 404** (1.1.3): with `uri_match_fn` at `NULL` —what `HTTPD_DEFAULT_CONFIG()` sets—
    // `esp_http_server` matches with `httpd_uri_match_simple`, which is an **exact** text comparison, and the `/*` that is
    // registered further down would only have matched a request that was literally `/*`. The wildcards are turned on by saying so, and the
    // symptom without it is the 404 of the IDF —`Nothing matches the given URI`— on **all** the routes, whatever comes from the
    // method. On the emulator it was never seen because there the server is ours and not the IDF's (docs/47).
    secure.httpd.uri_match_fn = httpd_uri_match_wildcard;
    secure.httpd.max_uri_handlers = 4;
    if (httpd_ssl_start(&g_server, &secure) != ESP_OK) {
      logf(pal::kLogWarn, "WEB", "the https server did not start");
      g_server = nullptr;
      return false;
    }
    httpd_uri_t everything = {};
    everything.uri = "/*";
    everything.method = HTTP_GET;
    everything.handler = &the_answer;
    // **And the result of the registration is not ignored**: a `/*` that does not go in is a server that answers 404 to everything, and that has to
    // come out on the console and not be guessed from the browser (docs/47).
    const esp_err_t got = httpd_register_uri_handler(g_server, &everything);
    if (got != ESP_OK) logf(pal::kLogWarn, "WEB", "the page route was not taken: %s", esp_err_to_name(got));
    everything.method = HTTP_POST;
    const esp_err_t posted = httpd_register_uri_handler(g_server, &everything);
    if (posted != ESP_OK) logf(pal::kLogWarn, "WEB", "the form route was not taken: %s", esp_err_to_name(posted));
    g_port = port;
    g_secure = true;

    // **And the 80, which only says where the door is** (docs/47): an `http://` that answers nothing looks like a dead device.
    httpd_config_t plain = HTTPD_DEFAULT_CONFIG();
    plain.server_port = 80;
    plain.max_uri_handlers = 1;
    // The same wildcard as above, and for the same reason: without it the 80 redirects nothing (docs/47).
    plain.uri_match_fn = httpd_uri_match_wildcard;
    if (httpd_start(&g_plain, &plain) == ESP_OK) {
      httpd_uri_t go = {};
      go.uri = "/*";
      go.method = HTTP_GET;
      go.handler = &the_hostile_answer;
      const esp_err_t went = httpd_register_uri_handler(g_plain, &go);
      if (went != ESP_OK) logf(pal::kLogWarn, "WEB", "the 80 route was not taken: %s", esp_err_to_name(went));
    } else {
      g_plain = nullptr;
    }
    logf(pal::kLogInfo, "WEB", "listening on %u, and 80 says where", static_cast<unsigned>(port));
    return true;
  }

  bool web_stop() override {
    if (g_server != nullptr) {
      httpd_ssl_stop(g_server);
      g_server = nullptr;
      g_port = 0;
      g_secure = false;
    }
    if (g_plain != nullptr) {
      httpd_stop(g_plain);
      g_plain = nullptr;
    }
    return true;
  }

  bool web_park(const WebRequest& req, WebReply& reply, uint32_t timeout_ms) override {
    return the_park(req, reply, timeout_ms);
  }

  bool web_take(WebPending& out) override {
    if (g_lot == nullptr || !g_parked || g_taken) return false;
    out = g_pending;
    g_taken = true;
    return true;
  }

  bool web_answer(const WebReply& reply) override {
    if (!g_parked || !g_taken) return false;
    g_answer.status = reply.status;
    snprintf(g_answer_type, sizeof g_answer_type, "%s", (reply.type != nullptr) ? reply.type : "text/plain");
    g_answer.len = (reply.len < sizeof g_answer_body - 1) ? reply.len : sizeof g_answer_body - 1;
    if (reply.body != nullptr) memcpy(g_answer_body, reply.body, g_answer.len);
    g_answer_body[g_answer.len] = '\0';
    g_taken = false;
    g_answered = true;
    xSemaphoreGive(g_answer_ready);
    return true;
  }

  WebCounters web_counters() const override { return g_counters; }
  uint32_t web_waiting() const override { return g_parked ? 1u : 0u; }
};

}  // namespace

IWebServer* esp32_web() {
  static Esp32Web instance;
  return &instance;
}

}  // namespace hal

#else  // this band serves no pages

#include "esp32/web.h"

namespace hal {
IWebServer* esp32_web() { return nullptr; }
}  // namespace hal

#endif
