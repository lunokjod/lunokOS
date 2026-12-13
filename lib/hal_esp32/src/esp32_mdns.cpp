// **The announcement of this board** (1.1.0): the mDNS component of Espressif behind the door of the HAL, so that the kernel asks the
// same of the board and of the emulator (docs/47, docs/50).
#include "esp32/web.h"

#if defined(LUNOK_MDNS) && LUNOK_MDNS && defined(__has_include)
#if __has_include(<mdns.h>)
#include <mdns.h>

#include <string.h>

#include "hal/hal.h"
#include "hal/log.h"

namespace hal {
namespace {

class Esp32Mdns : public IMdns {
 public:
  bool mdns_present() const override { return true; }

  // **The stack on and the name in place, with no service**: it is what the announcement and the question share (1.1.10).
  bool bring_it_up(const char* host) {
    // **The name goes in lower case to the mDNS** (docs/47): the `.local` does not distinguish capitals, and what is announced is the name of the
    // board as it is; what is compared in lower case is what travels.
    char lower[48];
    size_t at = 0;
    for (; host[at] != '\0' && at + 1 < sizeof lower; ++at) {
      const char c = host[at];
      lower[at] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    }
    lower[at] = '\0';
    if (mdns_init() != ESP_OK) {
      logf(pal::kLogWarn, "MDNS", "the mDNS stack did not start");
      return false;
    }
    if (mdns_hostname_set(lower) != ESP_OK) {
      mdns_free();
      return false;
    }
    mdns_instance_name_set(lower);
    snprintf(host_, sizeof host_, "%s", lower);
    started_ = true;
    return true;
  }

  bool mdns_start(const char* host) override {
    if (host == nullptr || host[0] == '\0') return false;
    if (started_) {
      if (strcmp(host_, host) == 0) return true;
      mdns_stop();
    }
    if (!bring_it_up(host)) return false;
    logf(pal::kLogInfo, "MDNS", "this board is %s.local", host_);
    return true;
  }

  bool mdns_stop() override {
    if (!started_) return true;
    mdns_free();
    started_ = false;
    host_[0] = '\0';
    return true;
  }

  bool mdns_is_on() const override { return started_; }
  const char* mdns_host() const override { return host_; }

  bool mdns_add(const char* type, const char* proto, uint16_t port, const char* const* keys,
                const char* const* values, uint32_t count) override {
    if (!started_ || type == nullptr || proto == nullptr) return false;
    if (count > kMdnsTxtMax) count = kMdnsTxtMax;
    mdns_txt_item_t txt[kMdnsTxtMax];
    for (uint32_t i = 0; i < count; ++i) {
      txt[i].key = keys[i];
      txt[i].value = values[i];
    }
    // **The key is never announced** (docs/47), and the kernel refuses it before; here it is looked at again because this door is public
    // for the system and an announced key is a key that no longer protects anything.
    for (uint32_t i = 0; i < count; ++i) {
      if (keys[i] != nullptr && strcmp(keys[i], "key") == 0) return false;
    }
    if (mdns_service_add(host_, type, proto, port, txt, count) != ESP_OK) return false;
    for (uint32_t i = 0; i < count; ++i) {
      // The instance name is this board's, which is what makes two cameras in a house tell themselves apart (docs/47).
      (void)mdns_service_txt_item_set(type, proto, keys[i], values[i]);
    }
    logf(pal::kLogInfo, "MDNS", "%s %s on port %u", type, proto, static_cast<unsigned>(port));
    return true;
  }

  // **Asking who is there** (1.1.0): the question the app that makes a catalogue will ask. The result is kept in a fixed table so that
  // an answer of mDNS does not make the heap of a page grow (docs/47, docs/75).
  bool mdns_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) override {
    count = 0;
    found_count_ = 0;
    if (type == nullptr || proto == nullptr) return false;
    // **Asking is not announcing yourself** (1.1.10, and it is what made the `cameras` app find nothing on the T5S3): a board that
    // only wants to see which cameras there are must not announce any service, but **the stack of the mDNS has to be on** or
    // `mdns_query_ptr` cannot even send the question. It is brought up here, with the name of this board and no service inside: what
    // is announced is decided by `mdns.service` and not by this call (docs/30, docs/47).
    if (!started_) {
      char name[32] = {0};
      board_name(name, sizeof name);
      if (!bring_it_up((name[0] != '\0') ? name : "lunokos")) {
        logf(pal::kLogWarn, "MDNS", "the question cannot go out: the mDNS stack did not start");
        return false;
      }
      logf(pal::kLogInfo, "MDNS", "the stack is up to ask, as %s.local, announcing nothing", host_);
    }
    mdns_result_t* results = nullptr;
    if (mdns_query_ptr(type, proto, timeout_ms, kMdnsFindMax, &results) != ESP_OK) return false;
    for (mdns_result_t* one = results; one != nullptr && found_count_ < kMdnsFindMax; one = one->next) {
      MdnsFound& out = found_[found_count_];
      snprintf(out.name, sizeof out.name, "%s", (one->instance_name != nullptr) ? one->instance_name : "");
      // **The name of the host with the `.local` the resolver needs** (1.2.2, and it is what made the first real photo fail):
      // the mDNS gives the name of the board plain —`lunokos-5346`—, and `getaddrinfo` with that finds nothing, because the resolver
      // of this system only looks at `.local` names (the ones of the mDNS) and the ones the real DNS knows. What is given upwards is
      // the **whole** name, which is what a URL needs; an address already carries dots and is not touched (docs/30, docs/47).
      const char* found = (one->hostname != nullptr) ? one->hostname : "";
      if (found[0] != '\0' && strchr(found, '.') == nullptr) {
        snprintf(out.host, sizeof out.host, "%s.local", found);
      } else {
        snprintf(out.host, sizeof out.host, "%s", found);
      }
      out.port = one->port;
      // The first IPv4 address that comes with the result; an IPv6 does not fit in a URL like the ones of this system.
      out.address[0] = '\0';
      for (mdns_ip_addr_t* node = one->addr; node != nullptr; node = node->next) {
        if (node->addr.type != ESP_IPADDR_TYPE_V4) continue;
        esp_ip4_addr_t v4 = node->addr.u_addr.ip4;
        snprintf(out.address, sizeof out.address, "%u.%u.%u.%u", static_cast<unsigned>(esp_ip4_addr1(&v4)),
                 static_cast<unsigned>(esp_ip4_addr2(&v4)), static_cast<unsigned>(esp_ip4_addr3(&v4)),
                 static_cast<unsigned>(esp_ip4_addr4(&v4)));
        break;
      }
      out.txt[0] = '\0';
      for (size_t i = 0; i < one->txt_count; ++i) {
        const size_t at = strlen(out.txt);
        snprintf(out.txt + at, sizeof out.txt - at, "%s%s=%s", (at > 0) ? ";" : "",
                 (one->txt[i].key != nullptr) ? one->txt[i].key : "",
                 (one->txt[i].value != nullptr) ? one->txt[i].value : "");
      }
      ++found_count_;
    }
    if (results != nullptr) mdns_query_results_free(results);
    count = static_cast<int32_t>(found_count_);
    return true;
  }

  bool mdns_found(uint32_t index, MdnsFound& out) const override {
    if (index >= found_count_) return false;
    out = found_[index];
    return true;
  }

 private:
  bool started_ = false;
  char host_[48] = {0};
  MdnsFound found_[kMdnsFindMax];
  uint32_t found_count_ = 0;
};

}  // namespace

IMdns* esp32_mdns() {
  static Esp32Mdns instance;
  return &instance;
}

}  // namespace hal

#else  // no mdns component in this build
namespace hal {
IMdns* esp32_mdns() { return nullptr; }
}  // namespace hal
#endif
#else  // this band does not announce anything
namespace hal {
IMdns* esp32_mdns() { return nullptr; }
}  // namespace hal
#endif
