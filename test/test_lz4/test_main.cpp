// **The LZ4 block format, read back** (docs/70): the blocks the host compressor wrote come back as the bytes
// they were, with the literals, the matches, an overlapping match and the 255-valued length bytes, and what is
// not a block is refused with its reason instead of writing past the output.
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "lz4/lz4.h"

void setUp(void) {}

void tearDown(void) {}

namespace {

// 30 bytes: "hello hello hello hello hello!" — literals and two matches.
const uint8_t kHello[] = {0x6F, 0x68, 0x65, 0x6C, 0x6C, 0x6F, 0x20, 0x06, 0x00, 0x00,
                          0x50, 0x65, 0x6C, 0x6C, 0x6F, 0x21};
const char kHelloText[] = "hello hello hello hello hello!";

// 300 equal bytes: a match whose length is carried in a 255-valied extra byte.
const uint8_t kRun[] = {0x1F, 0x61, 0x01, 0x00, 0xFF, 0x14, 0x50, 0x61, 0x61, 0x61, 0x61, 0x61};

// 40 counting bytes twice: literals of more than fifteen, carried in an extra length byte, then a match.
const uint8_t kLiterals[] = {0xFF, 0x19, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
                             0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                             0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,
                             0x28, 0x00, 0x10, 0x50, 0x23, 0x24, 0x25, 0x26, 0x27};

uint8_t g_out[512];

// **The compressor's harness** (1.2.16, docs/70): a table the caller lends and room for the biggest block it may
// write, so a round trip can be tried over anything.
uint16_t g_table[lz4::kTableWords];
uint8_t g_plain[8192];
uint8_t g_packed[8192 + 8192 / 255 + 32];
uint8_t g_back[8192];

}  // namespace

// **The blocks come back as the bytes they were**: a sentence with matches, a run whose match overlaps its
// own output, and literals longer than a nibble (docs/70).
static void test_a_block_comes_back_as_what_it_was(void) {
  uint32_t written = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(kHello, sizeof(kHello), g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_UINT32(strlen(kHelloText), written);
  TEST_ASSERT_EQUAL_MEMORY(kHelloText, g_out, written);

  written = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(kRun, sizeof(kRun), g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_UINT32(300, written);
  for (uint32_t i = 0; i < 300; ++i) TEST_ASSERT_EQUAL_UINT8('a', g_out[i]);

  written = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(kLiterals, sizeof(kLiterals), g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_UINT32(80, written);
  for (uint32_t i = 0; i < 80; ++i) TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(i % 40), g_out[i]);
}

// **What is not a block is refused with its reason**, and nothing is written past the output: a block cut
// short, a zero offset, an offset before the start, an output too small and no input at all.
static void test_a_block_that_is_not_one_is_refused(void) {
  uint32_t written = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kTruncated),
                        static_cast<int>(lz4::block(kHello, 2, g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kTruncated),
                        static_cast<int>(lz4::block(kHello, 0, g_out, sizeof(g_out), written)));
  const uint8_t zero_offset[] = {0x10, 'x', 0x00, 0x00, 0x00};
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::block(zero_offset, sizeof(zero_offset), g_out, sizeof(g_out), written)));
  const uint8_t far_offset[] = {0x10, 'x', 0x05, 0x00, 0x00};
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::block(far_offset, sizeof(far_offset), g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kNoRoom),
                        static_cast<int>(lz4::block(kHello, sizeof(kHello), g_out, 10, written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kNoRoom),
                        static_cast<int>(lz4::block(kRun, sizeof(kRun), g_out, 100, written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::block(nullptr, sizeof(kHello), g_out, sizeof(g_out), written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::block(kHello, sizeof(kHello), nullptr, sizeof(g_out), written)));
}

// **A block compressed by this library comes back as what it was and takes fewer bytes** (1.2.16, docs/70, docs/75):
// a text that repeats itself, a run of equal bytes whose match overlaps its own output, the short blocks that are all
// literals, an empty block and a block that does not compress at all.
static void test_a_block_compressed_comes_back_as_what_it_was(void) {
  uint32_t written = 0;
  for (uint32_t i = 0; i < 4000; ++i) {
    const char text[] = "launcher app=list version=1.0 board=t5s3\n";
    g_plain[i] = static_cast<uint8_t>(text[i % (sizeof(text) - 1)]);
  }
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::compress(g_plain, 4000, g_packed, sizeof(g_packed), g_table, written)));
  TEST_ASSERT_GREATER_THAN_UINT32(0, written);
  TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(4000, written, "a text that repeats itself did not compress");
  uint32_t unpacked = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(g_packed, written, g_back, sizeof(g_back), unpacked)));
  TEST_ASSERT_EQUAL_UINT32(4000, unpacked);
  TEST_ASSERT_EQUAL_MEMORY(g_plain, g_back, 4000);

  // A run of one byte: the match overlaps the output it is copying.
  for (uint32_t i = 0; i < 300; ++i) g_plain[i] = 'a';
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::compress(g_plain, 300, g_packed, sizeof(g_packed), g_table, written)));
  TEST_ASSERT_LESS_THAN_UINT32(20, written);
  unpacked = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(g_packed, written, g_back, sizeof(g_back), unpacked)));
  TEST_ASSERT_EQUAL_UINT32(300, unpacked);
  for (uint32_t i = 0; i < 300; ++i) TEST_ASSERT_EQUAL_UINT8('a', g_back[i]);

  // Every short block is literals, and the empty one is a single token.
  for (uint32_t len = 1; len <= 20; ++len) {
    for (uint32_t i = 0; i < len; ++i) g_plain[i] = static_cast<uint8_t>('A' + i);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                          static_cast<int>(lz4::compress(g_plain, len, g_packed, sizeof(g_packed), g_table, written)));
    unpacked = 0;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                          static_cast<int>(lz4::block(g_packed, written, g_back, sizeof(g_back), unpacked)));
    TEST_ASSERT_EQUAL_UINT32(len, unpacked);
    TEST_ASSERT_EQUAL_MEMORY(g_plain, g_back, len);
  }
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::compress(g_plain, 0, g_packed, sizeof(g_packed), g_table, written)));
  TEST_ASSERT_EQUAL_UINT32(1, written);
  unpacked = 7;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(g_packed, written, g_back, sizeof(g_back), unpacked)));
  TEST_ASSERT_EQUAL_UINT32(0, unpacked);

  // Bytes that do not repeat: whatever comes out has to come back the same.
  for (uint32_t i = 0; i < 1000; ++i) g_plain[i] = static_cast<uint8_t>((i * 37u + (i >> 3)) & 0xFFu);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::compress(g_plain, 1000, g_packed, sizeof(g_packed), g_table, written)));
  unpacked = 0;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kOk),
                        static_cast<int>(lz4::block(g_packed, written, g_back, sizeof(g_back), unpacked)));
  TEST_ASSERT_EQUAL_UINT32(1000, unpacked);
  TEST_ASSERT_EQUAL_MEMORY(g_plain, g_back, 1000);
}

// **What cannot be compressed is refused with its word** (1.2.16, docs/70): no room in the output, a null pointer
// and an input over the sixteen bits of the positions.
static void test_a_block_that_cannot_be_compressed_says_why(void) {
  uint32_t written = 0;
  for (uint32_t i = 0; i < 40; ++i) g_plain[i] = static_cast<uint8_t>('a' + (i % 26));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kNoRoom),
                        static_cast<int>(lz4::compress(g_plain, 40, g_packed, 8, g_table, written)));
  TEST_ASSERT_EQUAL_UINT32(0, written);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::compress(nullptr, 40, g_packed, sizeof(g_packed), g_table, written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::compress(g_plain, 40, nullptr, sizeof(g_packed), g_table, written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::compress(g_plain, 40, g_packed, sizeof(g_packed), nullptr, written)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(lz4::kBadData),
                        static_cast<int>(lz4::compress(g_plain, lz4::kMaxPlain + 1, g_packed, sizeof(g_packed), g_table,
                                                       written)));
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_block_comes_back_as_what_it_was);
  RUN_TEST(test_a_block_that_is_not_one_is_refused);
  RUN_TEST(test_a_block_compressed_comes_back_as_what_it_was);
  RUN_TEST(test_a_block_that_cannot_be_compressed_says_why);
  return UNITY_END();
}
