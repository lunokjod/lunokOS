// **L'anunci de la placa a la xarxa local** (1.1.0): el nom d'aquesta i els serveis que diu que té, que és el que fa que una
// altra màquina la trobi sense que ningú li digui cap adreça (docs/30, docs/47).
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
