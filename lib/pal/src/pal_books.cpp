// **The books of the memory** (0.190.0): the one place that knows which block is whose. The door of `IExtraMemory` calls the
// three doors of this file —taken, moved, released— and the prompt asks it what it has. Nothing belongs to any module: `lib/pal` does not know what
// a Lua interpreter is or a book is, and that is why what says who is asking here is a mark (`MemoryTag`).
//
// **And this file does not have a single static variable**: the table is the PAL's —it is given once, from the extra memory when the board
// has one— and it arrives here in every call, so the books do not cost a single byte of the Paper's RAM, which yesterday had
// three free (docs/75). What is there is **a header inside the same table**, which is where the current owner lives, and the rows that
// follow it.
#include <string.h>

#include "pal/pal.h"

namespace pal {
namespace {

// **A row of the book**: the pointer the caller has, the bytes it asked for, who asked and the app that was in front. Sixteen
// bytes of name and not a pointer to the app's, because an app's name lives in the interpreter and a block survives it —and what is read
// here is a list that has to be true hours later, when the app that asked for it is no longer there— (docs/75).
struct Row {
  void* block;
  uint32_t bytes;
  uint8_t owner;
  char app[16];
};

// **The head of the books**, the first bytes of the table the PAL gives: how many rows there are, how many asks did not fit, and who
// is asking right now —the head of the mark that `MemoryTag` pushes and pops— (docs/75).
struct Head {
  uint32_t magic;
  uint32_t slots;
  uint32_t lost;
  // **The ones that did not fit, per home** (0.192.92): the two homes have two totals and a bar of the memory paints them apart, so a
  // row that was lost has to be counted where it was asked for. Zero and one are the RAM and the extra memory, as everywhere else
  // in this layer (docs/75).
  uint32_t lost_in[2];
  uint8_t owner;
  char app[16];
};

constexpr uint32_t kMagic = 0x424B4C4DU;  // "MLKB", so a table of somebody else is not taken for the books

// **A quarter of the table is for the big blocks**: a Lua machine has thousands of small blocks alive and a few big ones, so a table
// that is first-fit fills up with the small ones and loses exactly what a person came to see. A block of `kBigBytes` or more may
// use the reserved rows even when the rest is full; the small ones never touch them (docs/75).
constexpr uint32_t kBigBytes = 4096;
constexpr uint32_t kReservedShare = 4;  // one row in four

// **The books of this call**: the table the PAL keeps, or nullptr when this platform has none —or before the first block, when there
// is nothing to write down yet— (docs/75).
Head* the_books() {
  void* table = extra_memory().books();
  if (table == nullptr) return nullptr;
  Head* head = static_cast<Head*>(table);
  if (head->magic != kMagic) return nullptr;
  return head;
}

Row* rows_of(Head* head) { return reinterpret_cast<Row*>(head + 1); }

uint32_t reserved_room(uint32_t slots) {
  const uint32_t share = slots / kReservedShare;
  return (share == 0) ? 0 : share;
}

void copy_the_name(char* to, const char* from) {
  if (from == nullptr) {
    to[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; i + 1 < 15 && from[i] != '\0'; ++i) to[i] = from[i];
  to[i] = '\0';
}

bool is_big(uint32_t bytes) { return bytes >= kBigBytes; }

// **A row for a block of these bytes**, from its own part of the table, or nullptr when the part is full (docs/75).
Row* a_free_row(Head* head, bool big) {
  Row* rows = rows_of(head);
  const uint32_t reserved = reserved_room(head->slots);
  const uint32_t limit = head->slots - reserved;
  if (big) {
    for (uint32_t i = limit; i < head->slots; ++i) {
      if (rows[i].block == nullptr) return &rows[i];
    }
  }
  for (uint32_t i = 0; i < limit; ++i) {
    if (rows[i].block == nullptr) return &rows[i];
  }
  // **And if the part of the small ones is full, a big block still fits**: a block of four kilobytes is worth a row of the small ones,
  // which will ask again at once (docs/75).
  if (big) {
    for (uint32_t i = limit; i < head->slots; ++i) {
      if (rows[i].block == nullptr) return &rows[i];
    }
  }
  return nullptr;
}

Row* the_row_of(Head* head, void* block) {
  Row* rows = rows_of(head);
  for (uint32_t i = 0; i < head->slots; ++i) {
    if (rows[i].block == block) return &rows[i];
  }
  return nullptr;
}

}  // namespace

const char* memory_owner_word(MemoryOwner who) {
  switch (who) {
    case kMemoryKernel:
      return "kernel";
    case kMemoryShell:
      return "shell";
    case kMemoryUi:
      return "ui";
    case kMemorySession:
      return "session";
    case kMemoryBook:
      return "book";
    case kMemoryThumb:
      return "thumb";
    case kMemorySplash:
      return "splash";
    case kMemoryLua:
      return "lua";
    case kMemoryMeter:
      return "meter";
    case kMemoryNet:
      return "net";
    case kMemoryBoard:
      return "board";
    case kMemoryOther:
      return "other";
    default:
      return "nobody";
  }
}

MemoryTag::MemoryTag(MemoryOwner who, const char* app) : books_(nullptr), was_owner_(kMemoryNobody), was_app_{} {
  // **The table before the name** (0.190.0): the table is made here if this is the first tag of the run, or the owner would be
  // written into a head that does not exist yet and the first hundreds of blocks would be nobody's (docs/75).
  extra_memory().open_the_books();
  books_ = the_books();
  if (books_ == nullptr) return;
  Head* head = static_cast<Head*>(books_);
  was_owner_ = head->owner;
  copy_the_name(was_app_, head->app);
  head->owner = static_cast<uint8_t>(who);
  copy_the_name(head->app, app);
}

MemoryTag::~MemoryTag() {
  if (books_ == nullptr) return;
  Head* head = static_cast<Head*>(books_);
  head->owner = was_owner_;
  copy_the_name(head->app, was_app_);
}

Scratch::Scratch(size_t bytes, MemoryOwner who, bool prefer_extra) : block_(nullptr) {
  if (bytes == 0) return;
  MemoryTag who_asks(who);
  block_ = extra_memory().allocate(bytes, prefer_extra);
}

Scratch::~Scratch() {
  if (block_ != nullptr) extra_memory().release(block_);
}

void memory_books_begin(void* table, size_t bytes) {
  if (table == nullptr || bytes < sizeof(Head) + sizeof(Row)) return;
  Head* head = static_cast<Head*>(table);
  head->slots = static_cast<uint32_t>((bytes - sizeof(Head)) / sizeof(Row));
  head->lost = 0;
  head->lost_in[0] = 0;
  head->lost_in[1] = 0;
  head->owner = kMemoryNobody;
  head->app[0] = '\0';
  Row* rows = rows_of(head);
  for (uint32_t i = 0; i < head->slots; ++i) {
    rows[i].block = nullptr;
    rows[i].bytes = 0;
    rows[i].owner = kMemoryNobody;
    rows[i].app[0] = '\0';
  }
  // **La marca va al final**: a table that is half written is not the books of anything, and the magic is what says that the block
  // is (docs/75).
  head->magic = kMagic;
}

void memory_book_taken(void* block, size_t bytes) {
  if (block == nullptr) return;
  Head* head = the_books();
  if (head == nullptr) return;
  Row* row = a_free_row(head, is_big(static_cast<uint32_t>(bytes)));
  if (row == nullptr) {
    ++head->lost;
    // **I en quina casa** (0.192.92): the pointer is the one thing that says where the bytes are, so the count of what the books
    // could not write down is kept apart for the two homes (docs/75).
    ++head->lost_in[extra_memory().in_the_extra(block) ? 1 : 0];
    return;
  }
  row->block = block;
  row->bytes = static_cast<uint32_t>(bytes);
  row->owner = head->owner;
  copy_the_name(row->app, head->app);
}

void memory_book_moved(void* was, void* block, size_t bytes) {
  if (block == nullptr) return;
  // **A `resize` of a block that was not there is a new block** (0.190.0): `realloc(NULL, n)` is how the interpreter asks for a block it has
  // never had, and looking for a row with a null pointer found **the first free one** —which is nobody's— and left the block without an
  // owner for ever. It was seen on the emulator: two hundred and forty-nine rows without an owner and all of Lua's with one (docs/75).
  if (was == nullptr) {
    memory_book_taken(block, bytes);
    return;
  }
  Head* head = the_books();
  if (head == nullptr) return;
  Row* row = the_row_of(head, was);
  if (row == nullptr) {
    memory_book_taken(block, bytes);
    return;
  }
  // **A row that moves does not change owner**: the bytes are the new ones and the rest of the row is the block's history, because a
  // `resize` is not a new request but the same block that has changed size (docs/75).
  row->block = block;
  row->bytes = static_cast<uint32_t>(bytes);
}

void memory_book_released(void* block) {
  Head* head = the_books();
  if (head == nullptr || block == nullptr) return;
  Row* row = the_row_of(head, block);
  if (row == nullptr) return;
  row->block = nullptr;
  row->bytes = 0;
  row->owner = kMemoryNobody;
  row->app[0] = '\0';
}

uint32_t memory_slots() {
  Head* head = the_books();
  return (head == nullptr) ? 0 : head->slots;
}

uint32_t memory_lost() {
  Head* head = the_books();
  return (head == nullptr) ? 0 : head->lost;
}

uint32_t memory_lost_in(uint8_t home) {
  Head* head = the_books();
  if (head == nullptr || home > 1) return 0;
  return head->lost_in[home];
}

MemoryHeld memory_held(uint8_t home) {
  MemoryHeld held;
  Head* head = the_books();
  if (head == nullptr || home > 1) return held;
  const Row* rows = rows_of(head);
  for (uint32_t i = 0; i < head->slots; ++i) {
    if (rows[i].block == nullptr) continue;
    // **The home is asked to the pointer and is not kept**: a block may move from one home to the other with a `resize`, and a row that
    // kept the home it was born in would paint the PSRAM's bytes in the bar of the RAM (docs/75).
    if (extra_memory().in_the_extra(rows[i].block) != (home == 1)) continue;
    held.blocks += 1;
    held.bytes += rows[i].bytes;
  }
  return held;
}

uint32_t memory_live() {
  Head* head = the_books();
  if (head == nullptr) return 0;
  const Row* rows = rows_of(head);
  uint32_t live = 0;
  for (uint32_t i = 0; i < head->slots; ++i) {
    if (rows[i].block != nullptr) ++live;
  }
  return live;
}

uint32_t memory_blocks(MemoryBlock* out, uint32_t cap) {
  Head* head = the_books();
  if (head == nullptr) return 0;
  const Row* rows = rows_of(head);
  uint32_t total = 0;
  uint32_t kept = 0;
  for (uint32_t i = 0; i < head->slots; ++i) {
    if (rows[i].block == nullptr) continue;
    ++total;
    if (out == nullptr || cap == 0) continue;
    // **The biggest first, placed where it goes**: the list a person reads is a few dozen rows and the table is a few hundred, so
    // an insertion into the caller's array is cheaper than sorting the table and it does not need a second one (docs/75). **And a
    // full list still accepts what is bigger than its last one**: without this a table whose big blocks are in the reserved
    // rows at the end —which is where the canvases of the ui are— printed only the small ones of the front (found on the emulator,
    // 18/11: three blocks of 779 873 B in `mem` and not one of them in the list).
    if (kept >= cap && rows[i].bytes <= out[cap - 1].bytes) continue;
    uint32_t at = (kept < cap) ? kept : cap - 1;
    while (at > 0 && out[at - 1].bytes < rows[i].bytes) {
      if (at < cap) out[at] = out[at - 1];
      --at;
    }
    out[at].block = rows[i].block;
    out[at].bytes = rows[i].bytes;
    out[at].owner = rows[i].owner;
    copy_the_name(out[at].app, rows[i].app);
    if (kept < cap) ++kept;
  }
  return total;
}

uint32_t memory_bills(MemoryBill* out, uint32_t cap) {
  Head* head = the_books();
  if (head == nullptr || out == nullptr) return 0;
  const Row* rows = rows_of(head);
  uint32_t groups = 0;
  for (uint32_t i = 0; i < head->slots; ++i) {
    if (rows[i].block == nullptr) continue;
    uint32_t at = groups;
    for (uint32_t g = 0; g < groups; ++g) {
      if (out[g].owner != rows[i].owner) continue;
      if (strncmp(out[g].app, rows[i].app, sizeof(out[g].app)) != 0) continue;
      at = g;
      break;
    }
    if (at == groups) {
      if (groups >= cap) continue;
      out[groups].owner = rows[i].owner;
      copy_the_name(out[groups].app, rows[i].app);
      out[groups].blocks = 0;
      out[groups].bytes = 0;
      ++groups;
    }
    out[at].blocks += 1;
    out[at].bytes += rows[i].bytes;
  }
  // **And the summary is read the same way as the list**: the module that holds the most bytes is the first line (docs/75).
  for (uint32_t i = 1; i < groups; ++i) {
    const MemoryBill row = out[i];
    uint32_t at = i;
    while (at > 0 && out[at - 1].bytes < row.bytes) {
      out[at] = out[at - 1];
      --at;
    }
    out[at] = row;
  }
  return groups;
}

// ---------------------------------------------------------------------------
// The counter of the whole heap (0.200.72)
// ---------------------------------------------------------------------------
//
// **These counters are the only static bytes of this file, and they have to be there**: the heap's hook is called before the table
// of the books exists —the table itself is asked to the heap— and the switch has to be able to say «no» from the first byte. They are eight bytes
// of the switch and 13 × 8 + 2 × 8 + 12 of counters, which is less than a row and a half of the books (docs/75).
namespace {

struct AskCount {
  uint32_t blocks;
  uint32_t bytes;
};

AskCount g_asks[kMemoryOther + 1] = {};
AskCount g_asks_in[2] = {};
uint32_t g_asks_blocks = 0;
uint32_t g_asks_bytes = 0;
uint32_t g_releases = 0;
// **Off from the factory**: whoever wants the number turns it on, and a system that does not want it does not even pay the addition (docs/75).
uint8_t g_counting = 0;
uint32_t g_counting_from = 1024;

}  // namespace

void set_the_counting(Counting how) { g_counting = static_cast<uint8_t>(how); }

Counting the_counting() { return static_cast<Counting>(g_counting); }

void set_the_counting_from(uint32_t bytes) { g_counting_from = (bytes == 0) ? 1 : bytes; }

uint32_t counting_from() { return g_counting_from; }

uint32_t heap_releases() { return __atomic_load_n(&g_releases, __ATOMIC_RELAXED); }

// **The hook speaks here and not the other way round**: the counters are `__atomic_fetch_add` because the radio, the interpreter and the shell ask
// from three tasks, and what there is not is any lock: a lock inside the heap's own hook is a deadlock waiting for the first nested
// allocation (docs/75).
void note_an_allocation(uint32_t bytes, uint32_t in_extra) {
  const uint8_t mode = g_counting;
  if (mode == 0) return;
  if (mode == 1 && bytes < g_counting_from) return;
  Head* head = the_books();
  uint8_t who = static_cast<uint8_t>(kMemoryNobody);
  if (head != nullptr && static_cast<uint8_t>(head->owner) <= static_cast<uint8_t>(kMemoryOther)) who = head->owner;
  __atomic_fetch_add(&g_asks[who].blocks, 1u, __ATOMIC_RELAXED);
  __atomic_fetch_add(&g_asks[who].bytes, bytes, __ATOMIC_RELAXED);
  AskCount& home = g_asks_in[(in_extra != 0u) ? 1 : 0];
  __atomic_fetch_add(&home.blocks, 1u, __ATOMIC_RELAXED);
  __atomic_fetch_add(&home.bytes, bytes, __ATOMIC_RELAXED);
  __atomic_fetch_add(&g_asks_blocks, 1u, __ATOMIC_RELAXED);
  __atomic_fetch_add(&g_asks_bytes, bytes, __ATOMIC_RELAXED);
}

// **A release does not give the size** —the IDF's hook only carries the pointer, and on top of that it comes after `multi_heap_free`—, so
// the only thing that is counted is the fact, and only with `all`: how many blocks have come back. The live bytes are from the census (docs/75).
void note_a_release() {
  if (g_counting != 2) return;
  __atomic_fetch_add(&g_releases, 1u, __ATOMIC_RELAXED);
}

HeapAsks heap_asks(MemoryOwner who) {
  HeapAsks out;
  out.counted = (g_counting != 0);
  if (!out.counted || who > kMemoryOther) return out;
  out.blocks = __atomic_load_n(&g_asks[who].blocks, __ATOMIC_RELAXED);
  out.bytes = __atomic_load_n(&g_asks[who].bytes, __ATOMIC_RELAXED);
  return out;
}

HeapAsks heap_asks_in(uint8_t home) {
  HeapAsks out;
  out.counted = (g_counting != 0);
  if (!out.counted || home > 1) return out;
  out.blocks = __atomic_load_n(&g_asks_in[home].blocks, __ATOMIC_RELAXED);
  out.bytes = __atomic_load_n(&g_asks_in[home].bytes, __ATOMIC_RELAXED);
  return out;
}

HeapMark::HeapMark()
    : blocks_(__atomic_load_n(&g_asks_blocks, __ATOMIC_RELAXED)),
      bytes_(__atomic_load_n(&g_asks_bytes, __ATOMIC_RELAXED)),
      counted_(g_counting != 0) {}

HeapAsks HeapMark::since() const {
  HeapAsks out;
  out.counted = counted_ && (g_counting != 0);
  if (!out.counted) return out;
  out.blocks = __atomic_load_n(&g_asks_blocks, __ATOMIC_RELAXED) - blocks_;
  out.bytes = __atomic_load_n(&g_asks_bytes, __ATOMIC_RELAXED) - bytes_;
  return out;
}

}  // namespace pal
