// The arena of the interpreter: a few big segments asked to the PAL where every
// Lua value lives, so the books of the memory see one block per segment and not
// one per string (1.2.15, docs/20, docs/75).
#pragma once

#include <stddef.h>

#include "luabind/luabind.h"

namespace luabind {
namespace pool {

// The allocator over segments. `ceiling` is only a hint for the size of a new
// segment; the ceiling of the app is checked by the caller (docs/20).
void* allocate(size_t bytes, size_t ceiling);
void* resize(void* block, size_t bytes, size_t ceiling);
void release(void* block);
ArenaStats stats();
void close();

}  // namespace pool
}  // namespace luabind
