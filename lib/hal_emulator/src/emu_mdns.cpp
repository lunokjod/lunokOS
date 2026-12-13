// **The mDNS of the emulator** (1.1.0): a registry and not a protocol. Port 5353 of the host belongs to avahi, and two mDNS at once on one
// machine is a fight that teaches nothing; what this model does do is **what the kernel asks of it**: which name is announced,
// which services and with which TXT, and refusing what the real board refuses (the key, which is never announced) (docs/47, docs/85).
#include "emu/web.h"

#include <string.h>

namespace emu {
namespace {

class FakeMdns : public hal::IMdns {
 public:
  bool mdns_present() const override { return true; }

  bool mdns_start(const char* host) override {
    if (host == nullptr || host[0] == '\0') return false;
    snprintf(host_, sizeof host_, "%s", host);
    on_ = true;
    return true;
  }

  bool mdns_stop() override {
    on_ = false;
    announced_count_ = 0;
    return true;
  }

  bool mdns_is_on() const override { return on_; }
  const char* mdns_host() const override { return host_; }

  bool mdns_add(const char* type, const char* proto, uint16_t port, const char* const* keys,
                const char* const* values, uint32_t count) override {
    if (!on_ || type == nullptr || proto == nullptr) return false;
    if (announced_count_ >= kMost) return false;
    Service& service = announced_[announced_count_];
    snprintf(service.type, sizeof service.type, "%s", type);
    snprintf(service.proto, sizeof service.proto, "%s", proto);
    service.port = port;
    snprintf(service.txt, sizeof service.txt, "%s", "");
    for (uint32_t i = 0; i < count && keys[i] != nullptr && values[i] != nullptr; ++i) {
      // **The key is never announced**, and the model refuses it just like the board (docs/47).
      if (strcmp(keys[i], "key") == 0) return false;
      const size_t at = strlen(service.txt);
      snprintf(service.txt + at, sizeof service.txt - at, "%s%s=%s", (at > 0) ? ";" : "", keys[i], values[i]);
    }
    ++announced_count_;
    return true;
  }

  // **What is asked does not travel anywhere**: the model answers what has already been announced right here, which is what makes
  // trying the cataloguing without a network possible (docs/85).
  bool mdns_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) override {
    (void)timeout_ms;
    count = 0;
    // **Asking is not announcing yourself, but the stack has to be up** (1.1.10): the board brings the mDNS up to ask the question and the
    // model has to say the same, which was what it was missing (docs/85).
    if (!on_ && proto != nullptr) {
      snprintf(host_, sizeof host_, "%s", "lunokos");
      on_ = true;
    }
    for (uint32_t i = 0; i < announced_count_; ++i) {
      if (strcmp(announced_[i].type, type) != 0) continue;
      if (strcmp(announced_[i].proto, proto) != 0) continue;
      found_[count] = announced_[i];
      ++count;
    }
    found_count_ = count;
    return true;
  }

  bool mdns_found(uint32_t index, hal::MdnsFound& out) const override {
    if (index >= found_count_) return false;
    const Service& service = found_[index];
    snprintf(out.name, sizeof out.name, "%s", host_);
    snprintf(out.host, sizeof out.host, "%s.local", host_);
    snprintf(out.address, sizeof out.address, "%s", "127.0.0.1");
    out.port = service.port;
    snprintf(out.txt, sizeof out.txt, "%s", service.txt);
    return true;
  }

 private:
  struct Service {
    char type[24] = {0};
    char proto[8] = {0};
    uint16_t port = 0;
    char txt[320] = {0};
  };
  static const uint32_t kMost = 4;
  bool on_ = false;
  char host_[48] = {0};
  Service announced_[kMost] = {};
  uint32_t announced_count_ = 0;
  Service found_[kMost] = {};
  uint32_t found_count_ = 0;
};

}  // namespace

hal::IMdns* the_mdns() {
  static FakeMdns instance;
  return &instance;
}

}  // namespace emu
