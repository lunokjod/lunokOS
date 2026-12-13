// **The name of the board on the local network, without a name server** (1.1.0): mDNS, the same protocol that makes a phone
// find `lunokOS-1A2B.local` without anyone having told it which address it has. The system already used it to announce the
// provisioning when the build carried it (`net.cpp`, `LUNOK_HAS_MDNS`); this opens the door so that an app announces **a service**
// —a camera, and some day another thing— and so that another board can find it (docs/30, docs/47, docs/50).
#ifndef LUNOK_HAL_MDNS_H
#define LUNOK_HAL_MDNS_H

#include <stddef.h>
#include <stdint.h>

namespace hal {

// **An announced service**, with whatever has to be said of it apart from the name. Four TXT pairs are more than enough for a camera and
// cost eight pointers: the key **is never announced** (docs/47).
// **Eight pairs, which is what the camera really announces** (1.1.7, docs/47): kind, name, board, ver, tls, path, shot and cert. With
// four, what the board said of itself was lost on the way and whoever found it did not know either if it spoke TLS or where the photo
// is asked for. What travels in a TXT is read by the whole network, and that is why the key is never there (docs/30).
const uint32_t kMdnsTxtMax = 8;

// **What has been found**: the name of the instance (`lunokOS-1A2B`), the host and the port, and the TXT already joined with `;` so that a
// page does not have to walk a list to show two words (docs/47).
struct MdnsFound {
  char name[48] = {0};
  char host[64] = {0};
  // **The address, which is what a URL needs when the name does not resolve** (1.2.2): the result of the question carries the A next to
  // the SRV, that is, whoever has found the camera already knows where it is and does not have to ask it to the DNS. With the certificate pinned, talking to it
  // by address is as safe as by name (docs/30, docs/47).
  char address[16] = {0};
  uint16_t port = 0;
  // Eight pairs with the certificate fingerprint inside do not fit in one hundred and twenty-eight bytes (docs/47).
  char txt[320] = {0};
};

// How many finds are kept at once. A house, not a warehouse.
const uint32_t kMdnsFindMax = 8;

class IMdns {
 public:
  virtual ~IMdns() {}
  // If this build carries the component and the board has a radio (docs/50).
  virtual bool mdns_present() const = 0;
  // **The name of this board**: the usual one, the one of the Bluetooth keyboard, without Bluetooth (`sys.name()`, docs/47).
  virtual bool mdns_start(const char* host) = 0;
  virtual bool mdns_stop() = 0;
  virtual bool mdns_is_on() const = 0;
  virtual const char* mdns_host() const = 0;
  // **A service**: `_lunokcam` and `_tcp`, a port and whatever is wanted to be said. It can be called more than once.
  virtual bool mdns_add(const char* type, const char* proto, uint16_t port,
                        const char* const* keys, const char* const* values, uint32_t count) = 0;
  // **Ask who is there**: it starts searching and says how many it has found when the time has passed. It is what the
  // app that catalogues the cameras will use (docs/47).
  virtual bool mdns_find(const char* type, const char* proto, uint32_t timeout_ms, int32_t& count) = 0;
  virtual bool mdns_found(uint32_t index, MdnsFound& out) const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_MDNS_H
