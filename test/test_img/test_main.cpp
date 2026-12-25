// **The pictures of a page** (docs/30): every family the system reads, decoded against the same plan so a
// decoder that loses its filters, its LZW or its transform shows it here; the refusals of the kinds this
// board does not read; and the whole path from the volume to the canvas of an app, which is what a page
// really does.
//
// **The samples of the netpbm family live with this test** (0.156.0): they were the ones of the demo app
// `images`, which was not an app of the paper project and went with the other sixty (0.152.6). The pictures are
// the same bytes and they are still the ones the numbers below were measured on.
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <unity.h>

#include "img/img.h"
#include "emu/options.h"
#include "emu/surface.h"
#include "hal/hal.h"
#include "kernel/display.h"
#include "kernel/meter.h"
#include "kernel/ui.h"
#include "kernel/vfs.h"
#include "pal/pal.h"

namespace ui = kernel::ui;

void setUp(void) {}

void tearDown(void) {}

namespace {

// **The same plan in six families**: what a decoder that loses its filters, its LZW or its transform gets
// wrong (docs/30). The plan lives with the tests and not with the demo, because the demo shows one picture
// per family —each format doing what it is good at— and a test needs them to be the same one.
const char* const kPlan[] = {
    // **And the same PNG with its rows in two pieces of stream** (0.189.55): a drawing program writes the compressed
    // rows in pieces of 65 536 bytes, and a reader that does not join two `IDAT` that follow each other refuses every
    // picture bigger than that —which is what the splash of the sleep was, docs/30.
    "plan.png", "split.png", "plan.jpg", "plan.bmp", "plan8.bmp", "plan.gif", "plan.ico",
};
const uint32_t kPlanCount = sizeof(kPlan) / sizeof(kPlan[0]);

// The netpbm family with its own pictures: a grey gradient, a colour one, and one bit a pixel, which is the
// smallest picture the format has.
const char* const kNetpbm[] = {"shades.pgm", "colours.ppm", "checks.pbm"};
const uint32_t kNetpbmCount = sizeof(kNetpbm) / sizeof(kNetpbm[0]);

bool g_booted = false;
char g_root[96];

// **An emulator with the glass of the Paper and the disk of the repository's `data`**: the pictures are copied
// into a little filesystem of this run so nothing of the machine's own state is touched (docs/85).
bool boot_emulator() {
  if (g_booted) return true;
  snprintf(g_root, sizeof(g_root), "/tmp/lunok-img-XXXXXX");
  if (mkdtemp(g_root) == nullptr) return false;
  char dir[128];
  snprintf(dir, sizeof(dir), "%s/littlefs/img", g_root);
  char command[256];
  snprintf(command, sizeof(command), "mkdir -p '%s'", dir);
  if (system(command) != 0) return false;
  snprintf(command, sizeof(command),
           "cp test/test_img/data/plan.* test/test_img/data/plan8.bmp test/test_img/data/split.png "
           "test/test_img/data/noise.bin test/test_img/data/progressive.jpg '%s/'",
           dir);
  if (system(command) != 0) return false;

  emu::Options opts = emu::options();
  opts.board = "m5stack-paper";
  opts.display = true;
  opts.delays = false;  // a paint that is instant: this suite is about the pixels, not the glass
  opts.fs_dir = g_root;
  emu::set_options(opts);
  kernel::display::boot(hal::platform());
  kernel::display::set_rotation(0);
  kernel::vfs::init(hal::platform());
  ui::boot(hal::platform(), 0);
  g_booted = true;
  return true;
}

// **The call a page makes**: a path, where it lands and how big, in the order the kernel has it (docs/30). The `mask`
// of the seventh argument is the transparency the app has to ask for (0.169.0): a page of this suite draws the picture
// as it always was, flattening what is transparent on the canvas.
bool draw(const char* path, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char*& code,
          const char*& reason) {
  return ui::image(x, y, w, h, path, nullptr, false, 0, 15, code, reason);
}

// The level of a pixel of the app's view (docs/30).
uint8_t view_level(uint16_t x, uint16_t y) {
  const ui::Canvas& view = ui::canvas();
  if (view.bits == nullptr || x >= view.width || y >= view.height) return 0;
  const uint8_t byte = view.bits[static_cast<uint32_t>(y) * view.stride + x / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
}

void wipe() {
  ui::attach();
  ui::clear(15, nullptr);
}

// **A small TPK2 pack with one RLE2 sprite** for the pack-cache tests: a two-by-two tile with two
// ink pixels and the rest transparent.
const uint8_t kTestSprite[] = {
    'R', 'L', 'E', '2', 2, 0, 2, 0,  // width 2, height 2
    2, 0x42, 0,                      // row 0: two ink pixels
    1,                               // row 1: the same as row 0
};

void put16(uint8_t* at, uint16_t value) {
  at[0] = static_cast<uint8_t>(value & 0xFF);
  at[1] = static_cast<uint8_t>(value >> 8);
}

void put32(uint8_t* at, uint32_t value) {
  for (int i = 0; i < 4; ++i) at[i] = static_cast<uint8_t>((value >> (i * 8)) & 0xFF);
}

uint32_t fnv1a32(const char* text) {
  uint32_t value = 2166136261u;
  for (const unsigned char* at = reinterpret_cast<const unsigned char*>(text); *at != '\0'; ++at) {
    value ^= *at;
    value *= 16777619u;
  }
  return value;
}

bool write_pack(const char* name, size_t total_size, bool valid = true, const char* dir = "littlefs/img",
                const uint8_t* sprite_pixels = kTestSprite, size_t sprite_bytes = sizeof(kTestSprite)) {
  static uint8_t bytes[640 * 1024];
  const char* sprite = "knight";
  const size_t header = 16;
  const size_t buckets = 2;
  const size_t directory = header + buckets * 2;
  const size_t payload_at = directory + 56;
  const size_t minimum = payload_at + sprite_bytes;
  if (total_size < minimum || total_size > sizeof(bytes)) return false;
  memset(bytes, 0, total_size);
  memcpy(bytes, valid ? "TPK2" : "NOK2", 4);
  put16(bytes + 4, 1);
  put16(bytes + 6, 1);  // one sprite
  put16(bytes + 8, static_cast<uint16_t>(buckets));
  put32(bytes + 12, static_cast<uint32_t>(directory));
  const uint32_t bucket = fnv1a32(sprite) % static_cast<uint32_t>(buckets);
  put16(bytes + header + bucket * 2, 1);
  memcpy(bytes + directory, sprite, strlen(sprite));
  put32(bytes + directory + 48, static_cast<uint32_t>(payload_at));
  put32(bytes + directory + 52, static_cast<uint32_t>(sprite_bytes));
  memcpy(bytes + payload_at, sprite_pixels, sprite_bytes);
  char path[160];
  snprintf(path, sizeof(path), "%s/%s/%s", g_root, dir, name);
  FILE* file = fopen(path, "wb");
  if (file == nullptr) return false;
  const bool ok = fwrite(bytes, 1, total_size, file) == total_size;
  fclose(file);
  return ok;
}

// **A TPK2 version 2 pack with one sprite and its box** (1.2.11): the 64-byte entry carries beside the name, the
// offset and the size the width, the height and the anchor of the sprite.
bool write_pack_box(const char* name, uint16_t w, uint16_t h, int16_t ax, int16_t ay, const char* dir) {
  static uint8_t bytes[256];
  const char* sprite = "knight";
  const size_t header = 16;
  const size_t buckets = 2;
  const size_t directory = header + buckets * 2;
  const size_t payload_at = directory + 64;
  const size_t total = payload_at + sizeof(kTestSprite);
  if (total > sizeof(bytes)) return false;
  memset(bytes, 0, total);
  memcpy(bytes, "TPK2", 4);
  put16(bytes + 4, 2);
  put16(bytes + 6, 1);
  put16(bytes + 8, static_cast<uint16_t>(buckets));
  put32(bytes + 12, static_cast<uint32_t>(directory));
  const uint32_t bucket = fnv1a32(sprite) % static_cast<uint32_t>(buckets);
  put16(bytes + header + bucket * 2, 1);
  memcpy(bytes + directory, sprite, strlen(sprite));
  put32(bytes + directory + 48, static_cast<uint32_t>(payload_at));
  put32(bytes + directory + 52, static_cast<uint32_t>(sizeof(kTestSprite)));
  put16(bytes + directory + 56, w);
  put16(bytes + directory + 58, h);
  put16(bytes + directory + 60, static_cast<uint16_t>(ax));
  put16(bytes + directory + 62, static_cast<uint16_t>(ay));
  memcpy(bytes + payload_at, kTestSprite, sizeof(kTestSprite));
  char path[160];
  snprintf(path, sizeof(path), "%s/%s/%s", g_root, dir, name);
  FILE* file = fopen(path, "wb");
  if (file == nullptr) return false;
  const bool ok = fwrite(bytes, 1, total, file) == total;
  fclose(file);
  return ok;
}

bool write_emulator_file(const char* dir, const char* name, const uint8_t* data, size_t size) {
  char folder[192];
  snprintf(folder, sizeof(folder), "%s/%s", g_root, dir);
  char command[256];
  snprintf(command, sizeof(command), "mkdir -p '%s'", folder);
  if (system(command) != 0) return false;
  char path[256];
  snprintf(path, sizeof(path), "%s/%s", folder, name);
  FILE* file = fopen(path, "wb");
  if (file == nullptr) return false;
  const bool ok = fwrite(data, 1, size, file) == size;
  fclose(file);
  return ok;
}

bool write_sprite_pack(const char* name, const uint8_t* sprite, size_t sprite_size, const char* dir) {
  static uint8_t bytes[1024];
  const char* key = "knight";
  const size_t header = 16;
  const size_t buckets = 2;
  const size_t directory = header + buckets * 2;
  const size_t payload_at = directory + 56;
  const size_t total = payload_at + sprite_size;
  if (total > sizeof(bytes)) return false;
  memset(bytes, 0, total);
  memcpy(bytes, "TPK2", 4);
  put16(bytes + 4, 1);
  put16(bytes + 6, 1);
  put16(bytes + 8, static_cast<uint16_t>(buckets));
  put32(bytes + 12, static_cast<uint32_t>(directory));
  const uint32_t bucket = fnv1a32(key) % static_cast<uint32_t>(buckets);
  put16(bytes + header + bucket * 2, 1);
  memcpy(bytes + directory, key, strlen(key));
  put32(bytes + directory + 48, static_cast<uint32_t>(payload_at));
  put32(bytes + directory + 52, static_cast<uint32_t>(sprite_size));
  memcpy(bytes + payload_at, sprite, sprite_size);
  return write_emulator_file(dir, name, bytes, total);
}

bool has_a_block_of_size(uint32_t bytes) {
  static pal::MemoryBlock rows[256];
  const uint32_t count = pal::memory_blocks(rows, 256);
  for (uint32_t i = 0; i < count && i < 256; ++i) {
    if (rows[i].bytes == bytes) return true;
  }
  return false;
}

// **A block of at least this many bytes held by the UI cache**: since 25/12/2026 the packs live in one arena of
// the whole budget (`kPackPreloadBytes`, 512 KiB on a board with no extra memory), so the books show one block of
// the budget and no block of a pack's own size (docs/75).
bool has_a_block_of_at_least(uint32_t bytes) {
  static pal::MemoryBlock rows[256];
  const uint32_t count = pal::memory_blocks(rows, 256);
  for (uint32_t i = 0; i < count && i < 256; ++i) {
    if (rows[i].owner == pal::kMemoryUi && rows[i].bytes >= bytes) return true;
  }
  return false;
}

// **Two packs stay cached at the same time** (1.2.1): using B does not release A, and A is still drawn
// from its cached bytes after the file on the card has changed.
void test_two_packs_are_cached_at_the_same_time(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  TEST_ASSERT_TRUE(write_pack("cache_a.tpk", 88));
  TEST_ASSERT_TRUE(write_pack("cache_b.tpk", 88));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/cache_a.tpk#knight", 0, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw a");
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/cache_b.tpk#knight", 2, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw b");
  TEST_ASSERT_TRUE(write_pack("cache_a.tpk", 88, false));
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/cache_a.tpk#knight", 4, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw a from its cached bytes");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(4, 0));
  wipe();
}

// **A decoded sprite of a pack dies with the pack slot** (1.2.3): once the pack is evicted, drawing the
// same path with a file of the same size and time reads the new bytes instead of the old decoded pixels.
void test_a_pack_sprite_cache_dies_with_its_pack_slot(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const size_t kPackBytes = 200 * 1024;
  static const uint8_t kEmptySprite[] = {'R', 'L', 'E', '2', 2, 0, 2, 0, 2, 0x02, 0, 1};
  TEST_ASSERT_TRUE(write_pack("gen_a.tpk", kPackBytes));
  TEST_ASSERT_TRUE(write_pack("gen_b.tpk", kPackBytes));
  TEST_ASSERT_TRUE(write_pack("gen_c.tpk", kPackBytes));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/gen_a.tpk#knight", 0, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw the sprite of the first pack");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, 0));
  TEST_ASSERT_TRUE(draw("/littlefs/img/gen_b.tpk#knight", 2, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(draw("/littlefs/img/gen_c.tpk#knight", 4, 0, 2, 2, code, reason));
  char path[256];
  snprintf(path, sizeof(path), "%s/littlefs/img/gen_a.tpk", g_root);
  struct stat before;
  TEST_ASSERT_EQUAL_INT(0, stat(path, &before));
  TEST_ASSERT_TRUE(write_pack("gen_a.tpk", kPackBytes, true, "littlefs/img", kEmptySprite, sizeof(kEmptySprite)));
  const struct timespec times[2] = {before.st_atim, before.st_mtim};
  TEST_ASSERT_EQUAL_INT(0, utimensat(AT_FDCWD, path, times, 0));
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/gen_a.tpk#knight", 10, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw the sprite after the pack was evicted");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(15, view_level(10, 0), "the old decoded sprite survived its pack slot");
  wipe();
}

// **The pack that was used last is the one kept** (1.2.1): three 200 KB packs do not fit the 512 KiB
// budget of a board without PSRAM, and the least recently used one is the one that leaves.
void test_the_pack_least_recently_used_is_the_one_that_leaves(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const size_t kPackBytes = 200 * 1024;
  TEST_ASSERT_TRUE(write_pack("lru_a.tpk", kPackBytes));
  TEST_ASSERT_TRUE(write_pack("lru_b.tpk", kPackBytes));
  TEST_ASSERT_TRUE(write_pack("lru_c.tpk", kPackBytes));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE(draw("/littlefs/img/lru_a.tpk#knight", 0, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(draw("/littlefs/img/lru_b.tpk#knight", 2, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(draw("/littlefs/img/lru_a.tpk#knight", 4, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(draw("/littlefs/img/lru_c.tpk#knight", 6, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(write_pack("lru_a.tpk", kPackBytes, false));
  TEST_ASSERT_TRUE(write_pack("lru_b.tpk", kPackBytes, false));
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/lru_a.tpk#knight", 8, 0, 2, 2, code, reason),
                           "the pack that was used last was evicted");
  TEST_ASSERT_FALSE_MESSAGE(draw("/littlefs/img/lru_b.tpk#knight", 10, 0, 2, 2, code, reason),
                            "the least recently used pack was kept");
  wipe();
}

// **A failed pack is not preloaded again until the app attaches** (1.2.1): the negative entry keeps the
// next draw from reading the whole file, and `attach_the_view` clears it with the rest of the view.
void test_a_failed_pack_is_not_preloaded_again_until_the_app_attaches(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const size_t kPackBytes = 5019;
  TEST_ASSERT_TRUE(write_pack("neg.tpk", kPackBytes, false));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_FALSE(draw("/littlefs/img/neg.tpk#knight", 0, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE(write_pack("neg.tpk", kPackBytes));
  TEST_ASSERT_TRUE(draw("/littlefs/img/neg.tpk#knight", 0, 0, 2, 2, code, reason));
  TEST_ASSERT_FALSE_MESSAGE(has_a_block_of_at_least(500 * 1024),
                            "the failed pack was preloaded again before the app attached");
  ui::attach();
  ui::clear(15, nullptr);
  TEST_ASSERT_TRUE(draw("/littlefs/img/neg.tpk#knight", 0, 0, 2, 2, code, reason));
  TEST_ASSERT_TRUE_MESSAGE(has_a_block_of_at_least(500 * 1024),
                           "the pack was not preloaded after the app attached");
  wipe();
}

// **The packs live in one arena of the whole budget** (25/12/2026, docs/75): two packs of 200 KiB fit in it at
// once, the books hold one block of the budget and no block of a pack's own size, and the arena is given back
// when the app attaches.
void test_the_packs_come_from_one_arena_of_the_budget(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const size_t kPackBytes = 200 * 1024;
  TEST_ASSERT_TRUE(write_pack("arena_a.tpk", kPackBytes));
  TEST_ASSERT_TRUE(write_pack("arena_b.tpk", kPackBytes));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/arena_a.tpk#knight", 0, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw a");
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/arena_b.tpk#knight", 2, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw b");
  TEST_ASSERT_FALSE_MESSAGE(has_a_block_of_size(static_cast<uint32_t>(kPackBytes)),
                            "a pack took a block of its own size and not a piece of the arena");
  TEST_ASSERT_TRUE_MESSAGE(has_a_block_of_at_least(500 * 1024), "the arena of the budget is not in the books");
  // The two files turn bad and both sprites still come out of the arena.
  TEST_ASSERT_TRUE(write_pack("arena_a.tpk", kPackBytes, false));
  TEST_ASSERT_TRUE(write_pack("arena_b.tpk", kPackBytes, false));
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/arena_a.tpk#knight", 4, 0, 2, 2, code, reason),
                           "the first pack of the arena was read from the card");
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/arena_b.tpk#knight", 6, 0, 2, 2, code, reason),
                           "the second pack of the arena was read from the card");
  wipe();
  TEST_ASSERT_FALSE_MESSAGE(has_a_block_of_at_least(500 * 1024),
                            "the arena was not given back when the app attached");
}

// **A pack over the budget is read from the card** (1.2.1): the fallback still draws the sprite and no
// whole-pack block is left in memory.
void test_a_pack_over_the_budget_is_read_from_the_card(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const size_t kPackBytes = 600 * 1024;
  TEST_ASSERT_TRUE(write_pack("big.tpk", kPackBytes));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/big.tpk#knight", 0, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw big from the card");
  TEST_ASSERT_FALSE_MESSAGE(has_a_block_of_size(static_cast<uint32_t>(kPackBytes)),
                            "a pack over the budget was preloaded");
  wipe();
}

// **A pack over the budget does not evict a cached one** (1.2.1): the failure of a pack that does not fit is
// remembered in its own list; the four cached packs stay whole and answer from memory.
void test_an_over_budget_pack_does_not_evict_a_cached_one(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  static const char* const kNames[] = {"keep_a.tpk", "keep_b.tpk", "keep_c.tpk", "keep_d.tpk"};
  const char* code = nullptr;
  const char* reason = nullptr;
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    TEST_ASSERT_TRUE(write_pack(kNames[i], 88));
    char path[128];
    snprintf(path, sizeof(path), "/littlefs/img/%s#knight", kNames[i]);
    TEST_ASSERT_TRUE_MESSAGE(draw(path, static_cast<uint16_t>(i * 2), 0, 2, 2, code, reason),
                             (reason != nullptr) ? reason : "cache a small pack");
  }
  TEST_ASSERT_TRUE(write_pack("huge.tpk", 600 * 1024));
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/huge.tpk#knight", 8, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw the over-budget pack from the card");
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    TEST_ASSERT_TRUE(write_pack(kNames[i], 88, false));
  }
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    char path[128];
    snprintf(path, sizeof(path), "/littlefs/img/%s#knight", kNames[i]);
    TEST_ASSERT_TRUE_MESSAGE(draw(path, static_cast<uint16_t>(i * 2), 0, 2, 2, code, reason),
                             "the over-budget pack evicted a cached one");
  }
  wipe();
}

// **Eight packs stay cached at once** (1.2.13): a room of Dungeon o'clock draws up to eight packs
// (creatures, its zone, trees, seasons, items, arches, bushes and benches), so the cache holds eight slots.
void test_eight_packs_are_cached_at_once(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  static const char* const kNames[] = {"s1.tpk", "s2.tpk", "s3.tpk", "s4.tpk",
                                        "s5.tpk", "s6.tpk", "s7.tpk", "s8.tpk"};
  const char* code = nullptr;
  const char* reason = nullptr;
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    TEST_ASSERT_TRUE(write_pack(kNames[i], 40 * 1024));
    char path[128];
    snprintf(path, sizeof(path), "/littlefs/img/%s#knight", kNames[i]);
    TEST_ASSERT_TRUE_MESSAGE(draw(path, static_cast<uint16_t>(i * 2), 0, 2, 2, code, reason),
                             (reason != nullptr) ? reason : "cache a pack");
  }
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    char path[160];
    snprintf(path, sizeof(path), "%s/littlefs/img/%s", g_root, kNames[i]);
    unlink(path);
  }
  for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i) {
    char path[128];
    snprintf(path, sizeof(path), "/littlefs/img/%s#knight", kNames[i]);
    TEST_ASSERT_TRUE_MESSAGE(draw(path, static_cast<uint16_t>(i * 2), 0, 2, 2, code, reason),
                             "a cached pack was evicted before a ninth one came");
  }
  wipe();
}

// **A sprite of a pack that could not be preloaded is decoded once** (1.2.13): a pack over the budget is
// read from the card on the first draw; its decoded sprite is kept, validated by the pack's size and time,
// so the next draw pays one `stat` and neither a read nor a second `stat` (docs/75).
void test_a_sprite_of_a_pack_over_the_budget_is_read_from_the_card_once(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  TEST_ASSERT_TRUE(write_pack("one.tpk", 600 * 1024));
  const char* code = nullptr;
  const char* reason = nullptr;
  const uint8_t stat = kernel::meter::storage_id(kernel::meter::kOpStat, kernel::meter::kUnitFlash);
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/one.tpk#knight", 0, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw the over-budget pack from the card");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(0, 0));
  kernel::meter::reset();
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/one.tpk#knight", 4, 0, 2, 2, code, reason),
                           (reason != nullptr) ? reason : "draw it again from the cached sprite");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(4, 0));
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, kernel::meter::calls(stat),
                                   "the decoded sprite of a pack over the budget was read from the card again");
  wipe();
}

// The bytes of a file of the host, for the tests of the decoder itself.
uint32_t read_host(const char* path, uint8_t* out, uint32_t cap) {
  FILE* file = fopen(path, "rb");
  if (file == nullptr) return 0;
  const size_t got = fread(out, 1, cap, file);
  fclose(file);
  return static_cast<uint32_t>(got);
}

struct Rows {
  uint8_t* bits = nullptr;
  uint32_t stride = 0;
  uint16_t width = 0;
  uint16_t height = 0;
};

void rows_sink(void* context, uint16_t y, const uint8_t* packed) {
  Rows& rows = *static_cast<Rows*>(context);
  if (y >= rows.height) return;
  memcpy(rows.bits + y * rows.stride, packed, rows.stride);
}

uint8_t rows_level(const Rows& rows, uint16_t x, uint16_t y) {
  const uint8_t byte = rows.bits[static_cast<uint32_t>(y) * rows.stride + x / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
}

// **The plan of the sample**: four quadrants (white, black, grey, a red) and a diagonal across them, so
// every decoder can be asked the same five questions and a decoder that is wrong answers one of them wrong
// (docs/30).
void check_the_plan(const Rows& rows, const char* name) {
  TEST_ASSERT_EQUAL_UINT16(96, rows.width);
  TEST_ASSERT_EQUAL_UINT16(72, rows.height);
  // The four corners of the quadrants, twelve pixels inside them. **A JPEG rings** around an edge, so the
  // flat white of a corner is 15 or one under it and the flat black is 0 or one over (docs/30).
  const uint8_t white = rows_level(rows, 12, 12);
  TEST_ASSERT_TRUE_MESSAGE(white >= 14, name);
  const uint8_t black = rows_level(rows, 84, 12);
  TEST_ASSERT_TRUE_MESSAGE(black <= 1, name);
  const uint8_t grey = rows_level(rows, 6, 66);
  TEST_ASSERT_TRUE_MESSAGE(grey == 7 || grey == 8, name);              // 128, dithered
  const uint8_t red = rows_level(rows, 86, 66);
  TEST_ASSERT_TRUE_MESSAGE(red == 4 || red == 5, name);                // 200,30,40 dithered to its luma
  // The diagonal crosses the middle of the picture.
  TEST_ASSERT_TRUE_MESSAGE(rows_level(rows, 48, 36) != 15, name);
}

// ---- the decoder itself (docs/30) ----

// Every sample of every family, decoded into rows of four bits and checked against the same plan.
void test_every_family_draws_the_same_plan(void) {
  static uint8_t file[2 << 20];
  static uint8_t scratch[3 << 20];
  for (uint32_t i = 0; i < kPlanCount; ++i) {
    char path[128];
    snprintf(path, sizeof(path), "test/test_img/data/%s", kPlan[i]);
    const uint32_t size = read_host(path, file, sizeof(file));
    TEST_ASSERT_GREATER_THAN_MESSAGE(0, size, path);

    img::Info info;
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::read_info(file, size, info), path);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(96, info.width, path);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(72, info.height, path);

    static uint8_t bits[96 * 48];
    Rows rows;
    rows.bits = bits;
    rows.stride = 48;
    rows.width = 96;
    rows.height = 72;
    memset(bits, 0xEE, sizeof(bits));
    const uint32_t need = img::scratch_bytes(file, size);
    TEST_ASSERT_TRUE_MESSAGE(need <= sizeof(scratch), path);
    img::RowSink sink(rows_sink, &rows);
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::decode(file, size, sink, scratch, sizeof(scratch)), path);
    check_the_plan(rows, path);
  }
}

// **A block that is smaller than the picture asks for is refused and never written past** (0.118.0): the state of a
// decoder —the table of a GIF, the header of a JPEG, the row it builds— lives in the block the caller gives, so the
// number `scratch_bytes` answers is a contract. Before this, a GIF needed 16 656 bytes of the stack and the board
// answered a page of pictures with an overflow in `loopTask` (docs/75, docs/85, docs/92 §33).
void test_a_block_that_is_smaller_than_the_picture_needs_is_refused(void) {
  static uint8_t file[2 << 20];
  static uint8_t scratch[3 << 20];
  static uint8_t bits[96 * 48];
  for (uint32_t i = 0; i < kPlanCount; ++i) {
    char path[128];
    snprintf(path, sizeof(path), "test/test_img/data/%s", kPlan[i]);
    const uint32_t size = read_host(path, file, sizeof(file));
    TEST_ASSERT_GREATER_THAN_MESSAGE(0, size, path);
    const uint32_t need = img::scratch_bytes(file, size);
    // **Every family asks for something now**, because every family builds the row it hands to the sink and keeps
    // its own state in the same block (0.118.0).
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(1, need, path);
    Rows rows;
    rows.bits = bits;
    rows.stride = 48;
    rows.width = 96;
    rows.height = 72;
    memset(bits, 0xEE, sizeof(bits));
    img::RowSink sink(rows_sink, &rows);
    // One byte short: `kNoRoom` and not a picture written over the end of the block.
    TEST_ASSERT_EQUAL_MESSAGE(img::kNoRoom, img::decode(file, size, sink, scratch, need - 1), path);
    // And the number it asked for is enough, which is the other half of the contract.
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::decode(file, size, sink, scratch, need), path);
  }
}

// A file of a family this board does not read is refused with the reason and not drawn wrong.
void test_the_pictures_this_board_does_not_read_say_so(void) {
  static uint8_t file[2 << 20];
  uint32_t size = read_host("test/test_img/data/progressive.jpg", file, sizeof(file));
  img::Info info;
  TEST_ASSERT_EQUAL(img::kUnsupported, img::read_info(file, size, info));
  size = read_host("test/test_img/data/interlaced.png", file, sizeof(file));
  TEST_ASSERT_EQUAL(img::kUnsupported, img::read_info(file, size, info));
}

// **A BMP compressed with RLE is an image of a family we read and not an unknown thing** (0.189.6): the format
// allows RLE8 and RLE4 and this reader does not do them —the stream of the format walks a row with its own escapes, which
// is not the run-length of `lib/rle`— so the answer is `kUnsupported`, and a caller that hears it knows the file is fine
// and the reader is not (docs/30).
void test_a_bmp_with_rle_says_it_is_not_read_and_not_that_it_is_unknown(void) {
  // A BMP of 2x2 pixels, 8 bits a pixel, and **the compression field of the DIB header set to one**, which is RLE8. The
  // header is written here because no paint program of this machine writes one.
  static const uint8_t rle_bmp[] = {
    'B', 'M', 58, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0,  // the file header: signature, size, reserved, where the rows are
    40, 0, 0, 0,                                     // the DIB header is the everyday forty bytes
    2, 0, 0, 0,                                       // two pixels wide
    2, 0, 0, 0,                                       // two rows high, and the last row first
    1, 0,                                             // one plane
    8, 0,                                             // eight bits a pixel
    1, 0, 0, 0,                                       // **BI_RLE8**, the compression this reader does not do
    4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    // the size of the image and the two resolutions
    0, 0, 0, 0, 0, 0, 0, 0,                            // the colours used and the important ones: the DIB is forty bytes
  };
  img::Info info;
  TEST_ASSERT_EQUAL(img::kUnsupported, img::read_info(rle_bmp, sizeof(rle_bmp), info));
  // **And the same file without the compression field is a good image**: the same header with a zero reads, which is
  // what makes this a case about the compression and not about the rest of the header.
  static uint8_t plain[sizeof(rle_bmp)];
  memcpy(plain, rle_bmp, sizeof(rle_bmp));
  plain[30] = 0;
  TEST_ASSERT_EQUAL(img::kOk, img::read_info(plain, sizeof(plain), info));
  TEST_ASSERT_EQUAL_UINT16(2, info.width);
  TEST_ASSERT_EQUAL_UINT16(2, info.height);
}

// What is not a picture at all, and what is a picture that was cut: two different answers, because they are
// two different problems (docs/30).
void test_a_broken_file_and_a_strange_one_are_told_apart(void) {
  static uint8_t file[2 << 20];
  img::Info info;
  uint32_t size = read_host("test/test_img/data/noise.bin", file, sizeof(file));
  TEST_ASSERT_EQUAL(img::kUnknown, img::read_info(file, size, info));
  size = read_host("test/test_img/data/truncated.png", file, sizeof(file));
  TEST_ASSERT_EQUAL(img::kTruncated, img::read_info(file, size, info));
}

// **The netpbm family with its own pictures**: a gradient goes from black to white, and one bit a pixel is
// two levels and nothing else (docs/30).
void test_the_netpbm_family_draws_its_own_pictures(void) {
  static uint8_t file[2 << 20];
  static uint8_t scratch[3 << 20];
  static uint8_t bits[96 * 48];
  for (uint32_t i = 0; i < kNetpbmCount; ++i) {
    char path[128];
    snprintf(path, sizeof(path), "test/test_img/data/%s", kNetpbm[i]);
    const uint32_t size = read_host(path, file, sizeof(file));
    TEST_ASSERT_GREATER_THAN_MESSAGE(0, size, path);
    img::Info info;
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::read_info(file, size, info), path);
    Rows rows;
    rows.bits = bits;
    rows.stride = 48;
    rows.width = 96;
    rows.height = 72;
    memset(bits, 0xEE, sizeof(bits));
    img::RowSink sink(rows_sink, &rows);
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::decode(file, size, sink, scratch, sizeof(scratch)), path);
    if (strcmp(kNetpbm[i], "checks.pbm") == 0) {
      // One bit: every pixel is the paper or the ink, and both are there.
      bool ink = false;
      bool paper = false;
      for (uint16_t y = 0; y < 72; y += 3) {
        for (uint16_t x = 0; x < 96; x += 3) {
          const uint8_t level = rows_level(rows, x, y);
          TEST_ASSERT_TRUE_MESSAGE(level == 0 || level == 15, path);
          if (level == 0) ink = true;
          if (level == 15) paper = true;
        }
      }
      TEST_ASSERT_TRUE(ink);
      TEST_ASSERT_TRUE(paper);
      continue;
    }
    if (strcmp(kNetpbm[i], "shades.pgm") == 0) {
      // Grey: black on the left and white on the right, and the middle is neither.
      TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(1, rows_level(rows, 1, 36), path);
      TEST_ASSERT_GREATER_OR_EQUAL_MESSAGE(14, rows_level(rows, 94, 36), path);
      const uint8_t middle = rows_level(rows, 48, 36);
      TEST_ASSERT_TRUE_MESSAGE(middle >= 6 && middle <= 9, path);
    } else {
      // Colour: the red goes up along a row and the blue comes down, so the two ends of the gradient are not
      // the same grey and the middle is another one (docs/30).
      const uint8_t left = rows_level(rows, 1, 36);
      const uint8_t right = rows_level(rows, 94, 36);
      TEST_ASSERT_GREATER_THAN_MESSAGE(left, right, path);
      TEST_ASSERT_TRUE_MESSAGE(left >= 3 && right <= 12, path);
    }
  }
}

// The family and the depth of each sample, which is what `ui.image_info` tells an app.
void test_the_info_of_every_family(void) {
  struct Expected {
    const char* name;
    const char* format;
    uint8_t depth;
  };
  static const Expected kExpected[] = {
      {"plan.png", "PNG", 24},  {"split.png", "PNG", 24}, {"plan.jpg", "JPEG", 24}, {"plan.bmp", "BMP", 24},
      {"plan8.bmp", "BMP", 8},  {"plan.gif", "GIF", 8},   {"plan.ico", "ICO", 32},
  };
  static uint8_t file[2 << 20];
  for (uint32_t i = 0; i < sizeof(kExpected) / sizeof(kExpected[0]); ++i) {
    char path[128];
    snprintf(path, sizeof(path), "test/test_img/data/%s", kExpected[i].name);
    const uint32_t size = read_host(path, file, sizeof(file));
    img::Info info;
    TEST_ASSERT_EQUAL_MESSAGE(img::kOk, img::read_info(file, size, info), kExpected[i].name);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(kExpected[i].format, info.format, kExpected[i].name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(kExpected[i].depth, info.depth, kExpected[i].name);
  }
}

// ---- the picture on the page (docs/30, docs/70) ----

// A picture drawn where the app says, at the size of the file.
void test_a_picture_lands_where_it_is_put(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/plan.png", 10, 20, 0, 0, code, reason),
                           (reason != nullptr) ? reason : "no reason");
  TEST_ASSERT_NULL(code);
  TEST_ASSERT_EQUAL_UINT8(15, view_level(16, 26));   // white, 6 inside
  TEST_ASSERT_EQUAL_UINT8(0, view_level(96, 26));    // black
  TEST_ASSERT_TRUE(view_level(16, 86) == 7 || view_level(16, 86) == 8);
  // Outside the picture the page is what it was.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(5, 30));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(10, 40 + 72));
  // And the picture left its damage, which is what a present paints (docs/30).
  TEST_ASSERT_GREATER_THAN(0, ui::damage_count());
}

// A size that is not the picture's is the picture scaled, quadrant by quadrant.
void test_a_picture_scales_to_the_size_it_is_given(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE(draw("/littlefs/img/plan.png", 0, 0, 48, 36, code, reason));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(4, 4));   // the white quadrant, at half size
  TEST_ASSERT_EQUAL_UINT8(0, view_level(44, 4));   // the black one
  TEST_ASSERT_TRUE(view_level(4, 32) == 7 || view_level(4, 32) == 8);
  // Half the picture: the page beyond 48 by 36 is untouched.
  TEST_ASSERT_EQUAL_UINT8(15, view_level(48, 20));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(20, 36));
}

// **Every family draws the same plan through the canvas too**, which is the whole path: the volume, the
// decoder, the rows and the pixels of the app (docs/30, docs/70).
void test_every_family_reaches_the_canvas(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  for (uint32_t i = 0; i < kPlanCount; ++i) {
    char path[128];
    snprintf(path, sizeof(path), "/littlefs/img/%s", kPlan[i]);
    wipe();
    const char* code = nullptr;
    const char* reason = nullptr;
    if (!draw(path, 0, 0, 96, 72, code, reason)) {
      char why[192];
      snprintf(why, sizeof(why), "%s: %s (%s)", path, (reason != nullptr) ? reason : "?",
               (code != nullptr) ? code : "?");
      TEST_FAIL_MESSAGE(why);
    }
    (void)code;
    TEST_ASSERT_GREATER_OR_EQUAL_MESSAGE(14, view_level(12, 12), path);
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(1, view_level(84, 12), path);
    const uint8_t grey = view_level(6, 66);
    TEST_ASSERT_TRUE_MESSAGE(grey == 7 || grey == 8, path);
    const uint8_t red = view_level(86, 66);
    TEST_ASSERT_TRUE_MESSAGE(red == 4 || red == 5, path);
  }
}

// A path an app may not name, a file that is not there, and a file that is not a picture: three refusals
// with a reason, which is what an app shows a person (docs/30, docs/70).
void test_a_picture_that_cannot_be_read_says_why(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_FALSE(draw("/littlefs/img/no-such.png", 0, 0, 0, 0, code, reason));
  TEST_ASSERT_NOT_NULL(reason);
  TEST_ASSERT_EQUAL_STRING("there is no such picture", reason);

  TEST_ASSERT_FALSE(draw("/littlefs/img/noise.bin", 0, 0, 0, 0, code, reason));
  TEST_ASSERT_EQUAL_STRING("E_INVAL", code);
  TEST_ASSERT_EQUAL_STRING("that is not a picture this board knows", reason);

  // A picture of a kind the board does not read is `E_UNSUPPORTED` and not a broken file (docs/30).
  TEST_ASSERT_FALSE(draw("/littlefs/img/progressive.jpg", 0, 0, 0, 0, code, reason));
  TEST_ASSERT_EQUAL_STRING("E_UNSUPPORTED", code);
}

// What a picture is, from the page's point of view (docs/30).
void test_the_info_of_a_picture_on_the_volume(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  char format[8];
  uint16_t width = 0;
  uint16_t height = 0;
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE(ui::image_info("/littlefs/img/plan.gif", format, sizeof(format), width, height, code,
                                  reason));
  TEST_ASSERT_EQUAL_STRING("GIF", format);
  TEST_ASSERT_EQUAL_UINT16(96, width);
  TEST_ASSERT_EQUAL_UINT16(72, height);
  TEST_ASSERT_FALSE(ui::image_info("/littlefs/img/no-such.png", format, sizeof(format), width, height, code,
                                   reason));
  TEST_ASSERT_EQUAL_STRING("there is no such picture", reason);
}

// **The box of a sprite lives in its pack** (1.2.11, docs/30, docs/75): the entry of a TPK2 version 2 pack carries
// the width, the height and the anchor of the sprite, and `ui::sprite_box` answers them. A pack of version 1 has
// no box and says so instead of guessing one, and a name that is not in the pack is no such picture.
void test_a_sprite_box_is_read_from_the_entry_of_its_pack(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  char command[160];
  snprintf(command, sizeof(command), "mkdir -p '%s/littlefs/apps/box'", g_root);
  TEST_ASSERT_EQUAL_INT(0, system(command));
  TEST_ASSERT_TRUE(write_pack_box("box.tpk", 12, 7, 5, 13, "littlefs/apps/box"));
  uint16_t width = 0;
  uint16_t height = 0;
  int16_t ax = 0;
  int16_t ay = 0;
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(ui::sprite_box("/apps/box/box.tpk#knight", width, height, ax, ay, code, reason),
                           (reason != nullptr) ? reason : "the box of the sprite");
  TEST_ASSERT_EQUAL_UINT16(12, width);
  TEST_ASSERT_EQUAL_UINT16(7, height);
  TEST_ASSERT_EQUAL_INT16(5, ax);
  TEST_ASSERT_EQUAL_INT16(13, ay);
  TEST_ASSERT_FALSE(ui::sprite_box("/apps/box/box.tpk#nope", width, height, ax, ay, code, reason));
  TEST_ASSERT_EQUAL_STRING("there is no such picture", reason);
  TEST_ASSERT_TRUE(write_pack("old.tpk", 88, true, "littlefs/apps/box"));
  TEST_ASSERT_FALSE(ui::sprite_box("/apps/box/old.tpk#knight", width, height, ax, ay, code, reason));
  TEST_ASSERT_EQUAL_STRING("the pack carries no box for this sprite", reason);
}

// **The cache of this system goes round** (0.146.0, docs/46 C11): `ics_header` and `ics_row` write the `ICS1` this
// library reads back, the row of an odd picture is written one column wider with paper in the last nibble —and not with
// the nibble a decoder left there, which is black—, a file cut in the middle of the write says so and a header of an odd
// width is a file of a writer that did not follow the rule.
void test_a_cache_is_written_and_read_back(void) {
  struct Copied {
    uint8_t rows[8][8];
    uint16_t count;
  };
  struct Sink {
    static void row(void* ctx, uint16_t y, const uint8_t* packed) {
      Copied* into = static_cast<Copied*>(ctx);
      if (y >= 8) return;
      memcpy(into->rows[y], packed, sizeof(into->rows[0]));
      into->count = static_cast<uint16_t>(y + 1);
    }
  };

  uint8_t file[64];
  const uint8_t rows[2][2] = {{0x01, 0x23}, {0x45, 0x67}};
  TEST_ASSERT_EQUAL_UINT32(12, img::ics_bytes(4, 2));
  img::ics_header(4, 2, file);
  uint32_t at = 8;
  for (int y = 0; y < 2; ++y) at += img::ics_row(4, rows[y], file + at, sizeof(file) - at);
  TEST_ASSERT_EQUAL_UINT32(12, at);

  img::Info info;
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(img::read_info(file, at, info)));
  TEST_ASSERT_EQUAL_STRING("ICS1", info.format);
  TEST_ASSERT_EQUAL_UINT16(4, info.width);
  TEST_ASSERT_EQUAL_UINT16(2, info.height);
  TEST_ASSERT_EQUAL_UINT8(4, info.depth);

  Copied copied = {};
  TEST_ASSERT_EQUAL_INT(
      0, static_cast<int>(img::decode(file, at, img::RowSink(Sink::row, &copied), nullptr, 0)));
  TEST_ASSERT_EQUAL_UINT16(2, copied.count);
  TEST_ASSERT_EQUAL_INT(0, memcmp(rows[0], copied.rows[0], 2));
  TEST_ASSERT_EQUAL_INT(0, memcmp(rows[1], copied.rows[1], 2));

  // **Five pixels are a byte and a half**: the file is written six wide and the last pixel is paper.
  uint8_t odd[16];
  const uint8_t odd_row[3] = {0x12, 0x34, 0xAB};  // the low nibble of the last byte is what a decoder left
  TEST_ASSERT_EQUAL_UINT32(11, img::ics_bytes(5, 1));
  img::ics_header(5, 1, odd);
  TEST_ASSERT_EQUAL_UINT32(3, img::ics_row(5, odd_row, odd + 8, sizeof(odd) - 8));
  TEST_ASSERT_EQUAL_UINT8(0xAF, odd[10]);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(img::read_info(odd, 11, info)));
  TEST_ASSERT_EQUAL_UINT16(6, info.width);

  // Cut in the middle of a row, and a header that says an odd width.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kTruncated), static_cast<int>(img::read_info(file, 11, info)));
  file[4] = 5;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kBadData), static_cast<int>(img::read_info(file, 12, info)));
}

struct Rle4Masks {
  uint8_t bits[3][10];
};

void rle4_mask_sink(void* context, uint16_t y, const uint8_t* packed) {
  Rle4Masks& masks = *static_cast<Rle4Masks*>(context);
  if (y < 3) memcpy(masks.bits[y], packed, sizeof(masks.bits[0]));
}

// **The four-bit RLE picture of the shaded tile packs** (docs/30): its level runs, its transparent runs and
// its repeated and empty row tokens keep the sixteen levels and the transparency apart.
void test_rle4_keeps_its_levels_and_transparency(void) {
  const uint8_t file[] = {
      'R', 'L', 'E', '4', 20, 0, 3, 0,
      2, 0x0A, 0x43, 0x0F, 0x04, 0x2F, 0x00,
      1,
      0,
  };
  img::Info info;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::read_info(file, sizeof(file), info)));
  TEST_ASSERT_EQUAL_STRING("RLE4", info.format);
  TEST_ASSERT_EQUAL_UINT16(20, info.width);
  TEST_ASSERT_EQUAL_UINT16(3, info.height);
  TEST_ASSERT_EQUAL_UINT8(4, info.depth);
  TEST_ASSERT_EQUAL_UINT32(4 * 2048, img::scratch_bytes(file, sizeof(file)));

  static uint8_t scratch[4 * 2048];
  uint8_t bits[3 * 10] = {};
  Rows rows;
  rows.bits = bits;
  rows.stride = 10;
  rows.width = 20;
  rows.height = 3;
  Rle4Masks masks = {};
  img::RowSink color_sink(rows_sink, &rows);
  img::RowSink mask_sink(rle4_mask_sink, &masks);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode(file, sizeof(file), color_sink, scratch,
                                                     sizeof(scratch), &mask_sink)));

  auto mask_nibble = [&](int y, int x) {
    const uint8_t byte = masks.bits[y][x / 2];
    return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
  };
  for (int x = 0; x < 10; ++x) {
    TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, static_cast<uint16_t>(x), 0));
    TEST_ASSERT_EQUAL_UINT8(0, mask_nibble(0, x));
  }
  for (int x = 10; x < 14; ++x) {
    TEST_ASSERT_EQUAL_UINT8(3, rows_level(rows, static_cast<uint16_t>(x), 0));
    TEST_ASSERT_EQUAL_UINT8(15, mask_nibble(0, x));
  }
  for (int x = 14; x < 18; ++x) {
    TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, static_cast<uint16_t>(x), 0));
    TEST_ASSERT_EQUAL_UINT8(0, mask_nibble(0, x));
  }
  for (int x = 18; x < 20; ++x) {
    TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, static_cast<uint16_t>(x), 0));
    TEST_ASSERT_EQUAL_UINT8(15, mask_nibble(0, x));
  }
  // The repeated row has the same colour and the same mask.
  TEST_ASSERT_EQUAL_INT(0, memcmp(bits, bits + 10, 10));
  TEST_ASSERT_EQUAL_INT(0, memcmp(masks.bits[0], masks.bits[1], 10));
  // The empty row is paper and transparent everywhere.
  for (int x = 0; x < 20; ++x) {
    TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, static_cast<uint16_t>(x), 2));
    TEST_ASSERT_EQUAL_UINT8(0, mask_nibble(2, x));
  }
}

// **The atlas of the tiles** (docs/30): the trimmed sprites of a pack are packed together in one RLE2 sheet and a
// sprite's directory payload is a `CRP2` descriptor that names the sheet and the sprite's rectangle. The crop is
// the picture, the erase rectangles clear the sprites packed inside it, and a repeated row copies the atlas and
// not the erased crop.
const uint8_t kAtlasPicture[] = {
    'R', 'L', 'E', '2', 6, 0, 4, 0,
    2, 0x42, 0x02, 0x42, 0x00,  // ink ink . . ink ink
    2, 0x01, 0x44, 0x01, 0x00,  // . ink ink ink ink .
    2, 0x41, 0x04, 0x41, 0x00,  // ink . . . . ink
    1,                          // the same as the row before
};

// **The same atlas inside the `LZ4A` container** (docs/30): the magic, the plain size, the width and height of
// the picture and the LZ4 block of the 24 RLE2 bytes.
const uint8_t kAtlasPacked[] = {0x4C, 0x5A, 0x34, 0x41, 0x18, 0x00, 0x00, 0x00, 0x06, 0x00, 0x04, 0x00, 0xF0,
                                0x09, 0x52, 0x4C, 0x45, 0x32, 0x06, 0x00, 0x04, 0x00, 0x02, 0x42, 0x02, 0x42,
                                0x00, 0x02, 0x01, 0x44, 0x01, 0x00, 0x02, 0x41, 0x04, 0x41, 0x00, 0x01};

struct RowBits {
  uint8_t bits[4][4];
};

void bits_sink(void* context, uint16_t y, const uint8_t* packed) {
  RowBits& bits = *static_cast<RowBits*>(context);
  if (y < 4) memcpy(bits.bits[y], packed, 4);
}

uint8_t bits_nibble(const RowBits& bits, int y, int x) {
  const uint8_t byte = bits.bits[y][x / 2];
  return ((x & 1) == 0) ? static_cast<uint8_t>(byte >> 4) : static_cast<uint8_t>(byte & 0x0F);
}

void test_rle2_atlas_crops_a_sprite_and_erases_its_neighbours(void) {
  static uint8_t scratch[4 * 2048];
  uint8_t bits[3 * 2] = {};
  Rows rows;
  rows.bits = bits;
  rows.stride = 2;
  rows.width = 4;
  rows.height = 3;
  RowBits masks = {};
  const uint16_t erase[4] = {0, 2, 1, 1};
  img::RowSink sink(rows_sink, &rows);
  img::RowSink mask_sink(bits_sink, &masks);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode_rle2_crop(kAtlasPicture, sizeof(kAtlasPicture), 0, 1, 4, 3,
                                                               erase, 1, sink, scratch, sizeof(scratch),
                                                               &mask_sink)));
  // Crop row 0 is atlas row 1: transparent, ink, ink, ink.
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 1, 0));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 2, 0));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 3, 0));
  TEST_ASSERT_EQUAL_UINT8(0, bits_nibble(masks, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(15, bits_nibble(masks, 0, 1));
  // Crop row 1 is atlas row 2 with the rectangle of the neighbour cleared: ink, transparent, transparent, transparent.
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 0, 1));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 1, 1));
  TEST_ASSERT_EQUAL_UINT8(0, bits_nibble(masks, 1, 0));
  // Crop row 2 is atlas row 3, the repeat of row 2: the erase of the row before does not touch it.
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 0, 2));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 1, 2));
  TEST_ASSERT_EQUAL_UINT8(15, bits_nibble(masks, 2, 0));
  // The crop of an odd width keeps the last nibble of its row empty.
  uint8_t odd[2] = {};
  Rows orows;
  orows.bits = odd;
  orows.stride = 2;
  orows.width = 3;
  orows.height = 1;
  img::RowSink odd_sink(rows_sink, &orows);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode_rle2_crop(kAtlasPicture, sizeof(kAtlasPicture), 0, 0, 3, 1,
                                                               nullptr, 0, odd_sink, scratch, sizeof(scratch))));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(orows, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(orows, 1, 0));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(orows, 2, 0));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(odd[1] & 0x0F));
}

// **The compressed atlas is the same picture** (docs/30): the `LZ4A` header answers the size of the picture and
// the scratch asks for the plain atlas and the four rows of the crop, and the crop comes out as the one of the
// RLE2 atlas.
void test_a_compressed_atlas_gives_the_same_crop(void) {
  img::Info info;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::read_info(kAtlasPacked, sizeof(kAtlasPacked), info)));
  TEST_ASSERT_EQUAL_STRING("RLE2", info.format);
  TEST_ASSERT_EQUAL_UINT16(6, info.width);
  TEST_ASSERT_EQUAL_UINT16(4, info.height);
  const uint32_t need = img::scratch_bytes(kAtlasPacked, sizeof(kAtlasPacked));
  static uint8_t scratch[4 * 2048 + 32];
  TEST_ASSERT_TRUE(need > sizeof(kAtlasPicture));
  TEST_ASSERT_TRUE(need <= sizeof(scratch));
  uint8_t bits[3 * 2] = {};
  Rows rows;
  rows.bits = bits;
  rows.stride = 2;
  rows.width = 4;
  rows.height = 3;
  const uint16_t erase[4] = {0, 2, 1, 1};
  img::RowSink sink(rows_sink, &rows);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode_rle2_crop(kAtlasPacked, sizeof(kAtlasPacked), 0, 1, 4, 3,
                                                               erase, 1, sink, scratch, need)));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 0, 0));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 1, 0));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 0, 1));
  TEST_ASSERT_EQUAL_UINT8(0, rows_level(rows, 0, 2));
  TEST_ASSERT_EQUAL_UINT8(15, rows_level(rows, 1, 2));
}

bool write_atlas_pack(const char* name, bool packed, const char* dir = "littlefs/img") {
  static uint8_t bytes[1024];
  const char* sprite = "knight";
  const uint8_t* atlas = packed ? kAtlasPacked : kAtlasPicture;
  const size_t atlas_size = packed ? sizeof(kAtlasPacked) : sizeof(kAtlasPicture);
  const size_t header = 16;
  const size_t buckets = 2;
  const size_t directory = header + buckets * 2;
  const size_t descriptor_at = directory + 56;
  const size_t descriptor_size = 32;
  const size_t atlas_at = descriptor_at + descriptor_size;
  const size_t total = atlas_at + atlas_size;
  memset(bytes, 0, total);
  memcpy(bytes, "TPK2", 4);
  put16(bytes + 4, 1);
  put16(bytes + 6, 1);
  put16(bytes + 8, static_cast<uint16_t>(buckets));
  put32(bytes + 12, static_cast<uint32_t>(directory));
  const uint32_t bucket = fnv1a32(sprite) % static_cast<uint32_t>(buckets);
  put16(bytes + header + bucket * 2, 1);
  memcpy(bytes + directory, sprite, strlen(sprite));
  put32(bytes + directory + 48, static_cast<uint32_t>(descriptor_at));
  put32(bytes + directory + 52, static_cast<uint32_t>(descriptor_size));
  memcpy(bytes + descriptor_at, "CRP2", 4);
  put32(bytes + descriptor_at + 4, static_cast<uint32_t>(atlas_at));
  put32(bytes + descriptor_at + 8, static_cast<uint32_t>(atlas_size));
  put16(bytes + descriptor_at + 12, 0);  // x
  put16(bytes + descriptor_at + 14, 1);  // y
  put16(bytes + descriptor_at + 16, 4);  // w
  put16(bytes + descriptor_at + 18, 3);  // h
  put16(bytes + descriptor_at + 20, 1);  // one erase rectangle
  put16(bytes + descriptor_at + 22, 0);
  put16(bytes + descriptor_at + 24, 0);  // erase x
  put16(bytes + descriptor_at + 26, 2);  // erase y
  put16(bytes + descriptor_at + 28, 1);  // erase w
  put16(bytes + descriptor_at + 30, 1);  // erase h
  memcpy(bytes + atlas_at, atlas, atlas_size);
  return write_emulator_file(dir, name, bytes, total);
}

void test_a_pack_sprite_is_cut_from_its_atlas(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  TEST_ASSERT_TRUE(write_atlas_pack("atlas.tpk", false));
  TEST_ASSERT_TRUE(write_atlas_pack("atlas_lz4.tpk", true));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/atlas.tpk#knight", 0, 0, 0, 0, code, reason),
                           (reason != nullptr) ? reason : "draw the crop");
  TEST_ASSERT_TRUE_MESSAGE(draw("/littlefs/img/atlas_lz4.tpk#knight", 8, 0, 0, 0, code, reason),
                           (reason != nullptr) ? reason : "draw the crop of the compressed atlas");
  for (uint16_t at = 0; at < 2; ++at) {
    const uint16_t ox = at * 8;
    TEST_ASSERT_EQUAL_UINT8(15, view_level(ox + 0, 0));
    TEST_ASSERT_EQUAL_UINT8(0, view_level(ox + 1, 0));
    TEST_ASSERT_EQUAL_UINT8(0, view_level(ox + 3, 0));
    TEST_ASSERT_EQUAL_UINT8(15, view_level(ox + 0, 1));
    TEST_ASSERT_EQUAL_UINT8(0, view_level(ox + 0, 2));
    TEST_ASSERT_EQUAL_UINT8(15, view_level(ox + 1, 2));
  }
  wipe();
}

// **A CRP2 descriptor that points outside the pack or into its header is refused** (1.2.3): a pack over
// the preload budget is read on demand, and the atlas bounds are checked against the file before any seek.
void test_a_crp2_outside_its_pack_is_refused(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  static uint8_t bytes[600 * 1024];
  const char* sprite = "knight";
  const size_t header = 16;
  const size_t buckets = 2;
  const size_t directory = header + buckets * 2;
  const size_t descriptor_at = directory + 56;
  const size_t descriptor_size = 32;
  const size_t total = sizeof(bytes);
  const auto build = [&](const char* name, uint32_t atlas_at, uint32_t atlas_size) {
    memset(bytes, 0, total);
    memcpy(bytes, "TPK2", 4);
    put16(bytes + 4, 1);
    put16(bytes + 6, 1);
    put16(bytes + 8, static_cast<uint16_t>(buckets));
    put32(bytes + 12, static_cast<uint32_t>(directory));
    const uint32_t bucket = fnv1a32(sprite) % static_cast<uint32_t>(buckets);
    put16(bytes + header + bucket * 2, 1);
    memcpy(bytes + directory, sprite, strlen(sprite));
    put32(bytes + directory + 48, static_cast<uint32_t>(descriptor_at));
    put32(bytes + directory + 52, static_cast<uint32_t>(descriptor_size));
    memcpy(bytes + descriptor_at, "CRP2", 4);
    put32(bytes + descriptor_at + 4, atlas_at);
    put32(bytes + descriptor_at + 8, atlas_size);
    put16(bytes + descriptor_at + 12, 0);
    put16(bytes + descriptor_at + 14, 0);
    put16(bytes + descriptor_at + 16, 4);
    put16(bytes + descriptor_at + 18, 3);
    put16(bytes + descriptor_at + 20, 0);
    return write_emulator_file("littlefs/img", name, bytes, total);
  };
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE(build("outside.tpk", static_cast<uint32_t>(total - 8), 24));
  TEST_ASSERT_FALSE_MESSAGE(draw("/littlefs/img/outside.tpk#knight", 0, 0, 0, 0, code, reason),
                            "an atlas outside the file was drawn");
  TEST_ASSERT_NOT_NULL(reason);
  TEST_ASSERT_EQUAL_STRING_MESSAGE("the sprite is not in its atlas", reason,
                                   "the atlas outside the pack did not say why");
  TEST_ASSERT_TRUE(build("header.tpk", 8, 24));
  TEST_ASSERT_FALSE_MESSAGE(draw("/littlefs/img/header.tpk#knight", 0, 0, 0, 0, code, reason),
                            "an atlas inside the pack header was drawn");
  TEST_ASSERT_NOT_NULL(reason);
  TEST_ASSERT_EQUAL_STRING_MESSAGE("the sprite is not in its atlas", reason,
                                   "the atlas inside the header did not say why");
  wipe();
}

// **GIF and ICO say which pixels are transparent** (1.1.98): both decoders now feed the mask sink when the
// caller asks for it, so a silhouette follows the drawing and not the whole rectangle. The GIF has a
// transparent palette index; the ICO is a 32-bit DIB with two transparent pixels.
void test_gif_and_ico_emit_masks_for_transparency(void) {
  static const uint8_t gif[] = {
      0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x02, 0x00, 0x02, 0x00, 0x81, 0x00, 0x00, 0x00, 0x00, 0x00,
      0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0xF9, 0x04, 0x01, 0x00, 0x00, 0x01,
      0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x00, 0x08, 0x07, 0x00, 0x01, 0x04,
      0x08, 0x00, 0x20, 0x20, 0x00, 0x3B,
  };
  static const uint8_t ico[] = {
      0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x02, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x40, 0x00,
      0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x04, 0x00,
      0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  };
  static uint8_t scratch[32 * 1024];
  uint8_t gif_color[2] = {0, 0};
  uint8_t gif_mask[2] = {0, 0};
  Rows color;
  color.bits = gif_color;
  color.stride = 1;
  color.width = 2;
  color.height = 2;
  Rows mask;
  mask.bits = gif_mask;
  mask.stride = 1;
  mask.width = 2;
  mask.height = 2;
  img::RowSink color_sink(rows_sink, &color);
  img::RowSink mask_sink(rows_sink, &mask);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, img::scratch_bytes(gif, sizeof(gif)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode(gif, sizeof(gif), color_sink, scratch, sizeof(scratch),
                                                     &mask_sink)));
  TEST_ASSERT_EQUAL_UINT8(0xF0, gif_mask[0]);
  TEST_ASSERT_EQUAL_UINT8(0x0F, gif_mask[1]);

  uint8_t ico_color[2] = {0, 0};
  uint8_t ico_mask[2] = {0, 0};
  Rows ico_rows;
  ico_rows.bits = ico_color;
  ico_rows.stride = 1;
  ico_rows.width = 2;
  ico_rows.height = 2;
  Rows ico_masks;
  ico_masks.bits = ico_mask;
  ico_masks.stride = 1;
  ico_masks.width = 2;
  ico_masks.height = 2;
  img::RowSink ico_color_sink(rows_sink, &ico_rows);
  img::RowSink ico_mask_sink(rows_sink, &ico_masks);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, img::scratch_bytes(ico, sizeof(ico)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(img::kOk),
                        static_cast<int>(img::decode(ico, sizeof(ico), ico_color_sink, scratch,
                                                     sizeof(scratch), &ico_mask_sink)));
  TEST_ASSERT_EQUAL_UINT8(0xF0, ico_mask[0]);
  TEST_ASSERT_EQUAL_UINT8(0x0F, ico_mask[1]);
}

// **The entity silhouette is painted around the opaque pixels of a sprite** (1.1.98): the kernel dilates
// the mask it collected while drawing and paints the ring in the level the app asks for. The cached RLE2
// sprite follows the same path, so the ring survives a second draw from the compact cache.
void test_the_entity_silhouette_is_painted_around_the_sprite(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  wipe();
  char command[160];
  snprintf(command, sizeof(command), "mkdir -p '%s/littlefs/apps/sil'", g_root);
  TEST_ASSERT_EQUAL_INT(0, system(command));
  TEST_ASSERT_TRUE(write_pack("sil.tpk", 88, true, "littlefs/apps/sil"));
  const char* code = nullptr;
  const char* reason = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(
      ui::image(10, 10, 2, 2, "/apps/sil/sil.tpk#knight", nullptr, true, 1, 7, code, reason),
      (reason != nullptr) ? reason : "draw with an entity silhouette");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(12, 12));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 9));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(8, 10));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(13, 10));

  TEST_ASSERT_TRUE_MESSAGE(
      ui::image(30, 10, 2, 2, "/apps/sil/sil.tpk#knight", nullptr, true, 1, 7, code, reason),
      (reason != nullptr) ? reason : "draw the cached compact sprite with a silhouette");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(30, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(29, 9));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(28, 10));

  TEST_ASSERT_TRUE(write_pack("sil2.tpk", 88, true, "littlefs/apps/sil"));
  TEST_ASSERT_TRUE_MESSAGE(
      ui::image(50, 10, 4, 4, "/apps/sil/sil2.tpk#knight", nullptr, true, 1, 7, code, reason),
      (reason != nullptr) ? reason : "draw a scaled sprite with a silhouette");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(50, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(49, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(54, 14));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(48, 10));
  TEST_ASSERT_TRUE_MESSAGE(
      ui::image(70, 10, 4, 4, "/apps/sil/sil2.tpk#knight", nullptr, true, 1, 7, code, reason),
      (reason != nullptr) ? reason : "draw the cached compact sprite scaled with a silhouette");
  TEST_ASSERT_EQUAL_UINT8(7, view_level(69, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(74, 14));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(68, 10));

  TEST_ASSERT_FALSE(ui::image(0, 0, 2, 2, "/apps/sil/sil.tpk#knight", nullptr, true, 6, 7, code, reason));
  TEST_ASSERT_EQUAL_STRING("E_INVAL", code);
  wipe();
  TEST_ASSERT_TRUE(ui::image(0, 0, 2, 2, "/apps/sil/sil.tpk#knight", nullptr, true, 0, 7, code, reason));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(2, 0));
  wipe();
}

// **The silhouette follows the opaque pixels, not the bounding box** (1.1.98): a 4x4 sprite with a single ink
// pixel at its corner gets a ring only around that corner, and `mask` keeps its old meaning for the transparent
// rest of the picture. The second draw comes from the cached compact form and gives the same ring.
void test_the_entity_silhouette_follows_the_drawn_shape(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  static const uint8_t corner[] = {
      'R', 'L', 'E', '2', 4, 0, 4, 0,
      2, 0x41, 0x00,  // ink at x=0, transparent for the rest of the row
      0, 0, 0,        // three transparent rows
  };
  TEST_ASSERT_TRUE(write_sprite_pack("corner.tpk", corner, sizeof(corner), "littlefs/apps/sil"));
  const char* code = nullptr;
  const char* reason = nullptr;
  const char* path = "/apps/sil/corner.tpk#knight";
  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 4, 4, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the fresh transparent sprite");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 11));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 11));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 11));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(13, 13));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(8, 8));

  TEST_ASSERT_TRUE_MESSAGE(ui::image(20, 10, 4, 4, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the cached transparent sprite");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(19, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(21, 11));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(23, 13));

  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 30, 4, 4, path, nullptr, false, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw with mask off and a silhouette");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 30));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 29));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(13, 33));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(8, 28));

  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 50, 4, 4, path, nullptr, true, 0, 7, code, reason),
                           (reason != nullptr) ? reason : "draw with no silhouette");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 50));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(13, 53));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(9, 49));
  wipe();
}

// **A transparent PNG gets the same silhouette fresh and from the cache**: only its one opaque pixel paints ink
// and grows a ring; the transparent rest of its 4x4 box stays as it was underneath.
void test_the_entity_silhouette_works_on_png_fresh_and_cached(void) {
  static const uint8_t png[] = {
      0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
      0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x08, 0x06, 0x00, 0x00, 0x00, 0xA9,
      0xF1, 0x9E, 0x7E, 0x00, 0x00, 0x00, 0x10, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0x60,
      0x60, 0x60, 0xF8, 0xCF, 0x40, 0x19, 0x00, 0x00, 0x40, 0x04, 0x01, 0x00, 0xBD, 0xA4, 0x3F,
      0x93, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
  };
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_emulator_file("littlefs/apps/sil", "clear.png", png, sizeof(png)));
  const char* code = nullptr;
  const char* reason = nullptr;
  const char* path = "/apps/sil/clear.png";
  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 4, 4, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the fresh transparent PNG");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 11));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(13, 13));

  TEST_ASSERT_TRUE_MESSAGE(ui::image(20, 10, 4, 4, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the cached transparent PNG");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(19, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(21, 11));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(23, 13));
  wipe();
}

// **An atlas crop and its erase are seen by the silhouette**: the erased pixel is transparent and becomes ring
// instead of ink, while a transparent corner outside the radius stays untouched.
void test_the_entity_silhouette_follows_an_atlas_crop_with_erase(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_atlas_pack("crop.tpk", false, "littlefs/apps/sil"));
  const char* code = nullptr;
  const char* reason = nullptr;
  const char* path = "/apps/sil/crop.tpk#knight";
  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 4, 3, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the atlas crop with a silhouette");
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(11, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 11));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 12));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(13, 12));

  TEST_ASSERT_TRUE_MESSAGE(ui::image(20, 10, 4, 3, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the cached atlas crop with a silhouette");
  TEST_ASSERT_EQUAL_UINT8(7, view_level(20, 11));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(20, 12));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(23, 12));
  wipe();
}

// **GIF and ICO transparency reaches the silhouette**: the two transparent pixels of their diagonal get the
// ring, which would not happen if the whole 2x2 rectangle were treated as opaque.
void test_the_entity_silhouette_follows_gif_and_ico_transparency(void) {
  static const uint8_t gif[] = {
      0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x02, 0x00, 0x02, 0x00, 0x81, 0x00, 0x00, 0x00, 0x00, 0x00,
      0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 0xF9, 0x04, 0x01, 0x00, 0x00, 0x01,
      0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x00, 0x08, 0x07, 0x00, 0x01, 0x04,
      0x08, 0x00, 0x20, 0x20, 0x00, 0x3B,
  };
  static const uint8_t ico[] = {
      0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x02, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x40, 0x00,
      0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x04, 0x00,
      0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  };
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_emulator_file("littlefs/apps/sil", "mask.gif", gif, sizeof(gif)));
  TEST_ASSERT_TRUE(write_emulator_file("littlefs/apps/sil", "mask.ico", ico, sizeof(ico)));
  static const char* const kPaths[] = {"/apps/sil/mask.gif", "/apps/sil/mask.ico"};
  const char* code = nullptr;
  const char* reason = nullptr;
  for (size_t i = 0; i < sizeof(kPaths) / sizeof(kPaths[0]); ++i) {
    wipe();
    ui::clear(5, nullptr);
    TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 2, 2, kPaths[i], nullptr, true, 1, 7, code, reason),
                             (reason != nullptr) ? reason : "draw the transparent picture with a silhouette");
    TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 10));
    TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 11));
    TEST_ASSERT_EQUAL_UINT8(5, view_level(13, 13));
    TEST_ASSERT_TRUE_MESSAGE(ui::image(20, 10, 2, 2, kPaths[i], nullptr, true, 1, 7, code, reason),
                             (reason != nullptr) ? reason : "draw the cached transparent picture with a silhouette");
    TEST_ASSERT_EQUAL_UINT8(7, view_level(21, 10));
    TEST_ASSERT_EQUAL_UINT8(7, view_level(20, 11));
    TEST_ASSERT_EQUAL_UINT8(5, view_level(23, 13));
  }
  wipe();
}

// **A partial redraw cuts the ring at all four edges**: the ring is painted inside the invalidated box and
// nowhere else, so a clipped paint leaves the paper outside the box whole.
void test_the_entity_silhouette_is_cut_at_all_four_edges(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_sprite_pack("clip.tpk", kTestSprite, sizeof(kTestSprite), "littlefs/apps/sil"));
  const char* path = "/apps/sil/clip.tpk#knight";
  const char* code = nullptr;
  const char* reason = nullptr;
  auto draw_in = [&](uint16_t rx, uint16_t ry, uint16_t rw, uint16_t rh) -> bool {
    wipe();
    ui::clear(5, nullptr);
    if (!ui::invalidate_rect(0, rx, ry, rw, rh)) return false;
    if (!ui::begin_draw(0)) return false;
    const bool ok = ui::image_on_canvas(0, 10, 10, 2, 2, path, nullptr, true, 1, 7, code, reason);
    if (!ui::end_draw(0)) return false;
    return ok;
  };

  TEST_ASSERT_TRUE_MESSAGE(draw_in(10, 9, 3, 4), "left cut");
  TEST_ASSERT_EQUAL_UINT8(5, view_level(9, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(12, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));

  TEST_ASSERT_TRUE_MESSAGE(draw_in(9, 10, 4, 3), "top cut");
  TEST_ASSERT_EQUAL_UINT8(5, view_level(10, 9));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 12));

  TEST_ASSERT_TRUE_MESSAGE(draw_in(9, 9, 3, 4), "right cut");
  TEST_ASSERT_EQUAL_UINT8(5, view_level(12, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(11, 9));

  TEST_ASSERT_TRUE_MESSAGE(draw_in(9, 9, 4, 3), "bottom cut");
  TEST_ASSERT_EQUAL_UINT8(5, view_level(10, 12));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(9, 11));
  wipe();
}

// **Later sprites cover earlier ones and the night inversion inverts the ring too**: the ring is painted
// after its own sprite, so a second sprite drawn on top of the first puts its ring over the first sprite's
// opaque pixels; an inversion of the map afterwards turns both the sprite and the ring.
void test_the_entity_silhouette_order_and_night_inversion(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_sprite_pack("order.tpk", kTestSprite, sizeof(kTestSprite), "littlefs/apps/sil"));
  const char* path = "/apps/sil/order.tpk#knight";
  const char* code = nullptr;
  const char* reason = nullptr;
  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 2, 2, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the first sprite");
  TEST_ASSERT_TRUE_MESSAGE(ui::image(11, 10, 2, 2, path, nullptr, true, 1, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the second sprite over the first");
  // The second opaque box covers x=11..12; its ring is painted after it over x=10 and x=13.
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(11, 10));
  TEST_ASSERT_EQUAL_UINT8(0, view_level(12, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(13, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 12));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(14, 10));
  TEST_ASSERT_TRUE(ui::invert(0, 0, 24, 24, nullptr));
  TEST_ASSERT_EQUAL_UINT8(8, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(15, view_level(11, 10));
  TEST_ASSERT_EQUAL_UINT8(8, view_level(13, 10));
  TEST_ASSERT_EQUAL_UINT8(10, view_level(14, 10));
  wipe();
}

// **A cached picture keeps its ring when the small row window cannot be allocated**: after the cache is
// warm, both homes are given eight kilobytes and the 4096-wide sprite needs more than that; the direct
// ring scan still paints the silhouette and the page does not fail.
void test_the_entity_silhouette_falls_back_without_scratch_memory(void) {
  TEST_ASSERT_TRUE(boot_emulator());
  TEST_ASSERT_TRUE(write_sprite_pack("oom.tpk", kTestSprite, sizeof(kTestSprite), "littlefs/apps/sil"));
  const char* path = "/apps/sil/oom.tpk#knight";
  const char* code = nullptr;
  const char* reason = nullptr;
  wipe();
  ui::clear(5, nullptr);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 2, 2, path, nullptr, true, 0, 7, code, reason),
                           (reason != nullptr) ? reason : "warm the cached sprite");
  ui::clear(5, nullptr);
  pal::set_memory_bytes(8192, 8192);
  TEST_ASSERT_TRUE_MESSAGE(ui::image(10, 10, 4096, 2, path, nullptr, true, 5, 7, code, reason),
                           (reason != nullptr) ? reason : "draw the cached sprite without scratch");
  TEST_ASSERT_EQUAL_UINT8(0, view_level(10, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(5, 10));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 5));
  TEST_ASSERT_EQUAL_UINT8(7, view_level(10, 16));
  TEST_ASSERT_EQUAL_UINT8(5, view_level(4, 4));
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_every_family_draws_the_same_plan);
  RUN_TEST(test_a_block_that_is_smaller_than_the_picture_needs_is_refused);
  RUN_TEST(test_the_netpbm_family_draws_its_own_pictures);
  RUN_TEST(test_the_pictures_this_board_does_not_read_say_so);
  RUN_TEST(test_a_bmp_with_rle_says_it_is_not_read_and_not_that_it_is_unknown);
  RUN_TEST(test_a_broken_file_and_a_strange_one_are_told_apart);
  RUN_TEST(test_the_info_of_every_family);
  RUN_TEST(test_a_picture_lands_where_it_is_put);
  RUN_TEST(test_a_picture_scales_to_the_size_it_is_given);
  RUN_TEST(test_every_family_reaches_the_canvas);
  RUN_TEST(test_a_picture_that_cannot_be_read_says_why);
  RUN_TEST(test_the_info_of_a_picture_on_the_volume);
  RUN_TEST(test_a_sprite_box_is_read_from_the_entry_of_its_pack);
  RUN_TEST(test_a_cache_is_written_and_read_back);
  RUN_TEST(test_rle4_keeps_its_levels_and_transparency);
  RUN_TEST(test_rle2_atlas_crops_a_sprite_and_erases_its_neighbours);
  RUN_TEST(test_a_compressed_atlas_gives_the_same_crop);
  RUN_TEST(test_a_pack_sprite_is_cut_from_its_atlas);
  RUN_TEST(test_a_crp2_outside_its_pack_is_refused);
  RUN_TEST(test_gif_and_ico_emit_masks_for_transparency);
  RUN_TEST(test_the_entity_silhouette_is_painted_around_the_sprite);
  RUN_TEST(test_the_entity_silhouette_follows_the_drawn_shape);
  RUN_TEST(test_the_entity_silhouette_works_on_png_fresh_and_cached);
  RUN_TEST(test_the_entity_silhouette_follows_an_atlas_crop_with_erase);
  RUN_TEST(test_the_entity_silhouette_follows_gif_and_ico_transparency);
  RUN_TEST(test_the_entity_silhouette_is_cut_at_all_four_edges);
  RUN_TEST(test_the_entity_silhouette_order_and_night_inversion);
  RUN_TEST(test_two_packs_are_cached_at_the_same_time);
  RUN_TEST(test_a_pack_sprite_cache_dies_with_its_pack_slot);
  RUN_TEST(test_the_pack_least_recently_used_is_the_one_that_leaves);
  RUN_TEST(test_a_failed_pack_is_not_preloaded_again_until_the_app_attaches);
  RUN_TEST(test_a_pack_over_the_budget_is_read_from_the_card);
  RUN_TEST(test_an_over_budget_pack_does_not_evict_a_cached_one);
  RUN_TEST(test_eight_packs_are_cached_at_once);
  RUN_TEST(test_a_sprite_of_a_pack_over_the_budget_is_read_from_the_card_once);
  RUN_TEST(test_the_packs_come_from_one_arena_of_the_budget);
  RUN_TEST(test_the_entity_silhouette_falls_back_without_scratch_memory);
  return UNITY_END();
}
