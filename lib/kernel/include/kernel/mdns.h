// **The board's announcement on the local network** (1.1.0): its name and the services it says it has, which is what makes another
// machine find it without anybody telling it any address (docs/30, docs/47).
#ifndef LUNOK_KERNEL_MDNS_H
#define LUNOK_KERNEL_MDNS_H

#include <stddef.h>
#include <stdint.h>

#include "luabind/luabind.h"

namespace kernel {
namespace mdns {

void boot();
bool available();
bool start(const char* host_or_null);
bool stop();
bool is_on();

}  // namespace mdns
}  // namespace kernel

#endif  // LUNOK_KERNEL_MDNS_H
