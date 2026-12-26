// The arena of the interpreter (1.2.15, docs/20, docs/75): the PAL gives a few
// big segments and every Lua block is carved out of them. The books of the
// memory see the segments, and not the thousands of small blocks a machine keeps
// open; the ceiling of the app still counts the live bytes, one by one.
#include "arena.h"

#include <stdint.h>
#include <string.h>

#include "pal/pal.h"

namespace luabind {
namespace pool {
namespace {

constexpr size_t kAlign = (sizeof(void*) >= 8) ? 16 : 8;
constexpr size_t kMinPayload = 2 * sizeof(void*);  // the two links of the free list live in the payload
constexpr size_t kUsed = 1;

constexpr uint32_t kLargeClass = 16;
constexpr uint32_t kClasses = kLargeClass + 1;
constexpr size_t kClassLimit[kLargeClass] = {16,  32,  48,  64,  96,   128,  192,  256,
                                             384, 512, 768, 1024, 1536, 2048, 3072, 4096};

constexpr size_t kSegmentMin = 16 * 1024;
constexpr size_t kSegmentMax = 128 * 1024;
constexpr size_t kSegmentRound = 4096;

// A piece of a segment: its header and, when it is free, the links of its class.
struct Chunk {
  size_t size;  // total bytes, this header included; bit 0 says used; 0 is the sentinel of the segment
  size_t prev;  // total bytes of the previous chunk of the segment; 0 in the first one
};

struct Links {
  Chunk* next;
  Chunk* prev;
};

struct Segment {
  Segment* next;
  void* raw;
  uint8_t* begin;
  uint8_t* end;
};

// The state of the arena lives inside its first segment and does not spend a byte
// of the board's RAM (docs/75).
struct Control {
  Segment* segments;
  Chunk* free[kClasses];
  size_t reserved_bytes;
  size_t reserved_in_ram;
  size_t reserved_in_extra;
  uint32_t segments_count;
  uint32_t segments_in_ram;
  uint32_t segments_in_extra;
};

Control* g_control = nullptr;

size_t total_of(const Chunk* c) { return c->size & ~kUsed; }
bool is_sentinel(const Chunk* c) { return c->size == 0; }
bool is_free(const Chunk* c) { return c->size != 0 && (c->size & kUsed) == 0; }
size_t payload_of(const Chunk* c) { return total_of(c) - sizeof(Chunk); }
Chunk* next_of(Chunk* c) { return reinterpret_cast<Chunk*>(reinterpret_cast<uint8_t*>(c) + total_of(c)); }
void* payload_at(Chunk* c) { return reinterpret_cast<uint8_t*>(c) + sizeof(Chunk); }
Chunk* chunk_of(void* payload) { return reinterpret_cast<Chunk*>(reinterpret_cast<uint8_t*>(payload) - sizeof(Chunk)); }
Links* links_of(Chunk* c) { return static_cast<Links*>(payload_at(c)); }

uint8_t* align_ptr(uint8_t* p) {
  const uintptr_t at = reinterpret_cast<uintptr_t>(p);
  return reinterpret_cast<uint8_t*>((at + (kAlign - 1)) & ~static_cast<uintptr_t>(kAlign - 1));
}

size_t rounded(size_t bytes, size_t to) { return (bytes + to - 1) & ~(to - 1); }

uint32_t class_of(size_t payload) {
  for (uint32_t k = 0; k < kLargeClass; ++k) {
    if (payload <= kClassLimit[k]) return k;
  }
  return kLargeClass;
}

void link_free(Control* ctl, Chunk* c) {
  const uint32_t k = class_of(payload_of(c));
  Links* l = links_of(c);
  l->prev = nullptr;
  l->next = ctl->free[k];
  if (l->next != nullptr) links_of(l->next)->prev = c;
  ctl->free[k] = c;
}

void unlink_free(Control* ctl, Chunk* c) {
  Links* l = links_of(c);
  if (l->prev != nullptr) {
    links_of(l->prev)->next = l->next;
  } else {
    ctl->free[class_of(payload_of(c))] = l->next;
  }
  if (l->next != nullptr) links_of(l->next)->prev = l->prev;
  l->next = nullptr;
  l->prev = nullptr;
}

// The first free chunk of its class or of a bigger one that holds `payload`.
Chunk* take_chunk(Control* ctl, size_t payload) {
  for (uint32_t k = class_of(payload); k < kClasses; ++k) {
    for (Chunk* c = ctl->free[k]; c != nullptr; c = links_of(c)->next) {
      if (payload_of(c) < payload) continue;
      unlink_free(ctl, c);
      return c;
    }
  }
  return nullptr;
}

// Leaves `c` with `payload` bytes and gives the rest back as a free chunk, when
// the rest can be a chunk of its own.
void split_chunk(Chunk* c, size_t payload) {
  const size_t have = payload_of(c);
  if (have < payload + sizeof(Chunk) + kMinPayload) return;
  Chunk* rest = reinterpret_cast<Chunk*>(static_cast<uint8_t*>(payload_at(c)) + payload);
  rest->size = have - payload;
  rest->prev = sizeof(Chunk) + payload;
  c->size = (sizeof(Chunk) + payload) | kUsed;
  next_of(rest)->prev = rest->size;
  link_free(g_control, rest);
}

Chunk* add_segment(size_t payload, size_t ceiling) {
  const bool first = (g_control == nullptr);
  const size_t area_needed = sizeof(Chunk) + payload + sizeof(Chunk);  // the chunk and the sentinel
  size_t want = ceiling / 8;
  if (want < kSegmentMin) want = kSegmentMin;
  if (want > kSegmentMax) want = kSegmentMax;
  if (want < area_needed) want = area_needed;
  want = rounded(want, kSegmentRound);
  const size_t headers = sizeof(Segment) + (first ? sizeof(Control) : 0) + 2 * kAlign;

  pal::IExtraMemory& memory = pal::extra_memory();
  size_t total = headers + want;
  void* raw = memory.has_the_extra() ? memory.allocate_in_the_extra(total) : memory.allocate(total, false);
  if (raw == nullptr && want > area_needed) {
    total = headers + area_needed;
    raw = memory.has_the_extra() ? memory.allocate_in_the_extra(total) : memory.allocate(total, false);
  }
  if (raw == nullptr) return nullptr;

  Segment* seg = reinterpret_cast<Segment*>(align_ptr(static_cast<uint8_t*>(raw)));
  uint8_t* after = reinterpret_cast<uint8_t*>(seg) + sizeof(Segment);
  Control* ctl = g_control;
  if (first) {
    after = align_ptr(after);
    ctl = reinterpret_cast<Control*>(after);
    memset(ctl, 0, sizeof(Control));
    g_control = ctl;
    after += sizeof(Control);
  }
  uint8_t* begin = align_ptr(after);
  const size_t header_used = static_cast<size_t>(begin - static_cast<uint8_t*>(raw));
  if (total < header_used || total - header_used < area_needed) {
    memory.release(raw);
    if (first) g_control = nullptr;
    return nullptr;
  }
  const size_t area = (total - header_used) & ~static_cast<size_t>(kAlign - 1);
  uint8_t* end = begin + area;
  Chunk* first_chunk = reinterpret_cast<Chunk*>(begin);
  Chunk* sentinel = reinterpret_cast<Chunk*>(end) - 1;
  first_chunk->size = area - sizeof(Chunk);
  first_chunk->prev = 0;
  sentinel->size = 0;
  sentinel->prev = first_chunk->size;

  seg->next = ctl->segments;
  seg->raw = raw;
  seg->begin = begin;
  seg->end = end;
  ctl->segments = seg;
  ctl->reserved_bytes += total;
  ++ctl->segments_count;
  if (memory.in_the_extra(raw)) {
    ctl->reserved_in_extra += total;
    ++ctl->segments_in_extra;
  } else {
    ctl->reserved_in_ram += total;
    ++ctl->segments_in_ram;
  }
  link_free(ctl, first_chunk);
  return first_chunk;
}

void free_chunk(Chunk* c) {
  Chunk* next = next_of(c);
  if (!is_sentinel(next) && is_free(next)) {
    unlink_free(g_control, next);
    const size_t merged = total_of(c) + total_of(next);
    c->size = merged;
    next_of(c)->prev = merged;
  } else {
    c->size &= ~kUsed;
  }
  if (c->prev != 0) {
    Chunk* prev = reinterpret_cast<Chunk*>(reinterpret_cast<uint8_t*>(c) - c->prev);
    if (is_free(prev)) {
      unlink_free(g_control, prev);
      const size_t merged = total_of(prev) + total_of(c);
      prev->size = merged;
      next_of(prev)->prev = merged;
      c = prev;
    }
  }
  link_free(g_control, c);
}

}  // namespace

void* allocate(size_t bytes, size_t ceiling) {
  if (bytes == 0 || bytes > static_cast<size_t>(-1) - kAlign) return nullptr;
  size_t payload = rounded(bytes, kAlign);
  if (payload < kMinPayload) payload = kMinPayload;
  if (g_control == nullptr) {
    if (add_segment(payload, ceiling) == nullptr) return nullptr;
  }
  Chunk* c = take_chunk(g_control, payload);
  if (c == nullptr) {
    if (add_segment(payload, ceiling) == nullptr) return nullptr;
    c = take_chunk(g_control, payload);
    if (c == nullptr) return nullptr;
  }
  split_chunk(c, payload);
  c->size |= kUsed;
  return payload_at(c);
}

void* resize(void* block, size_t bytes, size_t ceiling) {
  if (block == nullptr) return allocate(bytes, ceiling);
  if (bytes == 0) {
    release(block);
    return nullptr;
  }
  if (g_control == nullptr || bytes > static_cast<size_t>(-1) - kAlign) return nullptr;
  Chunk* c = chunk_of(block);
  const size_t have = payload_of(c);
  size_t payload = rounded(bytes, kAlign);
  if (payload < kMinPayload) payload = kMinPayload;
  if (payload <= have) {
    split_chunk(c, payload);
    c->size |= kUsed;
    return block;
  }
  Chunk* next = next_of(c);
  if (!is_sentinel(next) && is_free(next)) {
    const size_t merged = total_of(c) + total_of(next);
    if (merged >= sizeof(Chunk) + payload) {
      unlink_free(g_control, next);
      c->size = merged | kUsed;
      next_of(c)->prev = merged;
      split_chunk(c, payload);
      c->size |= kUsed;
      return block;
    }
  }
  void* moved = allocate(bytes, ceiling);
  if (moved == nullptr) return nullptr;
  memcpy(moved, block, (have < bytes) ? have : bytes);
  release(block);
  return moved;
}

void release(void* block) {
  if (block == nullptr || g_control == nullptr) return;
  free_chunk(chunk_of(block));
}

ArenaStats stats() {
  ArenaStats out;
  if (g_control == nullptr) return out;
  out.reserved_bytes = g_control->reserved_bytes;
  out.reserved_in_ram = g_control->reserved_in_ram;
  out.reserved_in_extra = g_control->reserved_in_extra;
  out.segments = g_control->segments_count;
  out.segments_in_ram = g_control->segments_in_ram;
  out.segments_in_extra = g_control->segments_in_extra;
  return out;
}

void close() {
  if (g_control == nullptr) return;
  Segment* s = g_control->segments;
  g_control = nullptr;
  pal::IExtraMemory& memory = pal::extra_memory();
  while (s != nullptr) {
    Segment* next = s->next;
    memory.release(s->raw);
    s = next;
  }
}

}  // namespace pool
}  // namespace luabind
