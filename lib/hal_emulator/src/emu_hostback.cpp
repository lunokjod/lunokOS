// The back of the phone's gesture, kept until the host asks for it (docs/85).
#include "emu/hostback.h"

#include <atomic>

namespace emu {
namespace {

// **Written by the thread of the app and read by the one of the kernel** (docs/85): one flag, and
// the exchange of `the_back_was_asked` is what makes one gesture one back even if the host is late.
std::atomic<bool> g_back_asked{false};

}  // namespace

void ask_the_back() { g_back_asked.store(true); }

bool the_back_was_asked() { return g_back_asked.exchange(false); }

}  // namespace emu
