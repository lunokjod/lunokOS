// **L'mDNS de l'emulador** (1.1.0): un registre i no un protocol. El 5353 del host és de l'avahi, i dos mDNS alhora en una
// màquina és una baralla que no ensenya res; el que aquest model sí que fa és **el que el nucli li demana**: quin nom s'anuncia,
// quins serveis i amb quins TXT, i refusar el que la placa de debò refusa (la clau, que no s'anuncia mai) (docs/47, docs/85).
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
      // **La clau no s'anuncia mai**, i el model ho refusa igual que la placa (docs/47).
      if (strcmp(keys[i], "key") == 0) return false;
      const size_t at = strlen(service.txt);
      snprintf(service.txt + at, sizeof service.txt - at, "%s%s=%s", (at > 0) ? ";" : "", keys[i], values[i]);
    }
    ++announced_count_;
    return true;
  }

  // **El que es pregunta no viatja enlloc**: el model contesta el que ja s'ha anunciat aquí mateix, que és el que fa possible
  // provar la catalogació sense xarxa (docs/85).
  bool mdns_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) override {
    (void)timeout_ms;
    count = 0;
    // **Preguntar no és anunciar-se, però la pila ha de ser dreta** (1.1.10): la placa puja l'mDNS per fer la pregunta i el
    // model ha de dir el mateix, que era el que li faltava (docs/85).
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
