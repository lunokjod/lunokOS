// **The web service of the emulator** (1.1.0): a real socket at 127.0.0.1, a task of the host that listens and the doorman of the kernel
// called from there. It is the same path the board does —task of the server, routes of inside answered there, routes of
// the app parked until the turn of the app— and that is why what is tried here is what is flashed there (docs/47, docs/85).
//
// **What is not there is the TLS**: the certificate and the encryption are validated on the board with `openssl s_client`, and the model says so with
// an empty fingerprint and with `web.caps().web` true but `tls` false (docs/85).
#include "emu/web.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <string>

// **`MSG_NOSIGNAL`** so that a client that hangs up does not kill the process with a signal (docs/85).
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#include "emu/options.h"
#include "pal/pal.h"

namespace emu {
namespace {

const uint32_t kBodyCap = 4096;
const char kBoundary[] = "lunokframe";

class HostStream : public hal::WebStream {
 public:
  explicit HostStream(int fd) : fd_(fd) {}

  bool send(const void* data, size_t len) override {
    const char* at = static_cast<const char*>(data);
    size_t left = len;
    while (left > 0) {
      const ssize_t wrote = ::send(fd_, at, left, MSG_NOSIGNAL);
      if (wrote <= 0) return false;
      at += wrote;
      left -= static_cast<size_t>(wrote);
    }
    return true;
  }

  bool send_part(const void* data, size_t len) override {
    char head[128];
    const int written = snprintf(head, sizeof head,
                                 "--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %zu\r\n\r\n", kBoundary, len);
    if (written <= 0) return false;
    if (!send(head, static_cast<size_t>(written))) return false;
    if (!send(data, len)) return false;
    return send("\r\n", 2);
  }

 private:
  int fd_;
};

class HostWebServer : public hal::IWebServer {
 public:
  ~HostWebServer() override { web_stop(); }

  bool web_present() const override { return true; }
  // **Sense xifrat**: el model no fa TLS (docs/85).
  bool web_secure() const override { return false; }
  uint16_t web_port() const override { return port_; }
  bool web_is_on() const override { return listening_ != 0; }
  const char* web_fingerprint() const override { return ""; }
  void web_set_handler(hal::WebHandler fn, void* ctx) override {
    handler_ = fn;
    handler_ctx_ = ctx;
  }

  bool web_start(uint16_t port) override {
    (void)port;
    if (listening_ != 0) return true;
    const int32_t want = emu::options().web_port;
    if (want <= 0 || want > 65535) return false;
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int yes = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<uint16_t>(want));
    if (::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0) {
      ::close(fd);
      return false;
    }
    if (::listen(fd, 4) != 0) {
      ::close(fd);
      return false;
    }
    listening_ = fd;
    port_ = static_cast<uint16_t>(want);
    pthread_create(&thread_, nullptr, &HostWebServer::serve, this);
    return true;
  }

  bool web_stop() override {
    if (listening_ == 0) return false;
    const int fd = listening_;
    listening_ = 0;
    ::shutdown(fd, SHUT_RDWR);
    ::close(fd);
    pthread_join(thread_, nullptr);
    port_ = 0;
    return true;
  }

  // **Parking**: the thread of the server waits here for the turn of the app, which is the one with the page (docs/47).
  bool web_park(const hal::WebRequest& req, hal::WebReply& reply, uint32_t timeout_ms) override {
    pthread_mutex_lock(&lock_);
    if (parked_) {
      pthread_mutex_unlock(&lock_);
      return false;
    }
    snprintf(pending_.method, sizeof pending_.method, "%s", req.method);
    snprintf(pending_.path, sizeof pending_.path, "%s", req.path);
    snprintf(pending_.query, sizeof pending_.query, "%s", req.query);
    snprintf(pending_.client, sizeof pending_.client, "%s", req.client);
    parked_ = true;
    answered_ = false;
    pthread_cond_broadcast(&wake_);
    const int64_t deadline = pal::system().millis() + timeout_ms;
    while (parked_ && !answered_) {
      const int64_t left = deadline - pal::system().millis();
      if (left <= 0) break;
      struct timespec until = {};
      clock_gettime(CLOCK_REALTIME, &until);
      until.tv_sec += static_cast<time_t>(left / 1000);
      until.tv_nsec += static_cast<long>((left % 1000) * 1000000);
      if (until.tv_nsec >= 1000000000) {
        until.tv_sec += 1;
        until.tv_nsec -= 1000000000;
      }
      pthread_cond_timedwait(&wake_, &lock_, &until);
    }
    const bool ok = answered_;
    if (ok) {
      reply.status = answer_.status;
      snprintf(answer_type_, sizeof answer_type_, "%s", answer_.type);
      reply.type = answer_type_;
      reply.body = answer_body_;
      reply.len = static_cast<uint32_t>(answer_len_);
    }
    parked_ = false;
    answered_ = false;
    pthread_mutex_unlock(&lock_);
    if (!ok) ++timeouts_;
    return ok;
  }

  bool web_take(hal::WebPending& out) override {
    pthread_mutex_lock(&lock_);
    if (!parked_ || taken_) {
      pthread_mutex_unlock(&lock_);
      return false;
    }
    out = pending_;
    taken_ = true;
    pthread_mutex_unlock(&lock_);
    return true;
  }

  bool web_answer(const hal::WebReply& reply) override {
    pthread_mutex_lock(&lock_);
    if (!parked_ || !taken_) {
      pthread_mutex_unlock(&lock_);
      return false;
    }
    answer_.status = reply.status;
    answer_.type = "text/plain";
    snprintf(answer_type_, sizeof answer_type_, "%s", (reply.type != nullptr) ? reply.type : "text/plain");
    answer_len_ = (reply.len < kBodyCap) ? reply.len : kBodyCap - 1;
    if (reply.body != nullptr) memcpy(answer_body_, reply.body, answer_len_);
    answer_body_[answer_len_] = '\0';
    answered_ = true;
    taken_ = false;
    pthread_cond_broadcast(&wake_);
    pthread_mutex_unlock(&lock_);
    return true;
  }

  hal::WebCounters web_counters() const override {
    hal::WebCounters counters;
    counters.requests = requests_;
    counters.pictures = 0;
    counters.refused = refused_;
    counters.timeouts = timeouts_;
    counters.bytes_out = bytes_out_;
    return counters;
  }

  uint32_t web_waiting() const override { return parked_ ? 1u : 0u; }

 private:
  static void* serve(void* argument) { return static_cast<HostWebServer*>(argument)->the_loop(); }

  void* the_loop() {
    while (listening_ != 0) {
      sockaddr_in from = {};
      socklen_t from_len = sizeof from;
      const int client = ::accept(listening_, reinterpret_cast<sockaddr*>(&from), &from_len);
      if (client < 0) break;
      serve_one(client, from);
      ::shutdown(client, SHUT_RDWR);
      ::close(client);
    }
    return nullptr;
  }

  void serve_one(int client, const sockaddr_in& from) {
    char buffer[2048];
    const ssize_t got = ::recv(client, buffer, sizeof buffer - 1, 0);
    if (got <= 0) return;
    buffer[got] = '\0';
    ++requests_;

    hal::WebRequest request;
    static std::string method;
    static std::string target;
    method.clear();
    target.clear();
    const char* at = buffer;
    while (*at != '\0' && *at != ' ') method.push_back(*at++);
    while (*at == ' ') ++at;
    while (*at != '\0' && *at != ' ' && *at != '\r' && *at != '\n') target.push_back(*at++);

    static std::string path;
    static std::string query;
    path.clear();
    query.clear();
    const size_t mark = target.find('?');
    if (mark == std::string::npos) {
      path = target;
    } else {
      path = target.substr(0, mark);
      query = target.substr(mark + 1);
    }
    char who[16] = {0};
    snprintf(who, sizeof who, "%s", inet_ntoa(from.sin_addr));
    request.method = method.c_str();
    request.path = path.c_str();
    request.query = query.c_str();
    request.client = who;

    hal::WebReply reply;
    if (handler_ == nullptr || !handler_(request, reply, handler_ctx_)) {
      const char* missing = "{\"error\":\"E_PATH\",\"message\":\"no handler\"}";
      const int head = snprintf(buffer, sizeof buffer,
                                "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n"
                                "Connection: close\r\n\r\n",
                                strlen(missing));
      HostStream out(client);
      out.send(buffer, static_cast<size_t>(head));
      out.send(missing, strlen(missing));
      return;
    }
    if (reply.status == 401) ++refused_;
    const char* type = (reply.type != nullptr) ? reply.type : "text/plain";
    char head[512];
    int written = snprintf(head, sizeof head, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\n", reply.status,
                           (reply.status < 300) ? "OK" : "Error", type);
    if (reply.filename != nullptr) {
      written += snprintf(head + written, sizeof head - static_cast<size_t>(written),
                          "Content-Disposition: inline; filename=\"%s\"\r\n", reply.filename);
    }
    if (reply.header_name != nullptr && reply.header_value != nullptr) {
      written += snprintf(head + written, sizeof head - static_cast<size_t>(written), "%s: %s\r\n", reply.header_name,
                          reply.header_value);
    }
    // **A body with a streaming function does not carry `Content-Length`**: it is an MJPEG and what closes it is the end of what the
    // function sends (docs/47).
    if (reply.stream == nullptr) {
      written += snprintf(head + written, sizeof head - static_cast<size_t>(written), "Content-Length: %u\r\n",
                          reply.len);
    }
    written += snprintf(head + written, sizeof head - static_cast<size_t>(written), "Connection: close\r\n\r\n");
    HostStream out(client);
    if (!out.send(head, static_cast<size_t>(written))) return;
    size_t sent = static_cast<size_t>(written);
    if (reply.stream != nullptr) {
      reply.stream(out, reply.stream_ctx);
    } else if (reply.body != nullptr && reply.len > 0) {
      out.send(reply.body, reply.len);
      sent += reply.len;
    }
    bytes_out_ += static_cast<uint32_t>(sent);
  }

  hal::WebHandler handler_ = nullptr;
  void* handler_ctx_ = nullptr;
  int listening_ = 0;
  uint16_t port_ = 0;
  pthread_t thread_ = 0;
  pthread_mutex_t lock_ = PTHREAD_MUTEX_INITIALIZER;
  pthread_cond_t wake_ = PTHREAD_COND_INITIALIZER;
  hal::WebPending pending_ = {};
  // The response of the app: the body is **copied** because the string of Lua can die whenever it wants (docs/47).
  hal::WebReply answer_ = {};
  char answer_type_[64] = {0};
  char answer_body_[kBodyCap] = {0};
  uint32_t answer_len_ = 0;
  bool parked_ = false;
  bool taken_ = false;
  bool answered_ = false;
  uint32_t requests_ = 0;
  uint32_t refused_ = 0;
  uint32_t timeouts_ = 0;
  uint32_t bytes_out_ = 0;
};

}  // namespace

hal::IWebServer* the_web_server() {
  if (emu::options().web_port <= 0) return nullptr;
  static HostWebServer instance;
  return &instance;
}

}  // namespace emu
