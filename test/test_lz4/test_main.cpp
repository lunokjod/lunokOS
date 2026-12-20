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

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_a_block_comes_back_as_what_it_was);
  RUN_TEST(test_a_block_that_is_not_one_is_refused);
  return UNITY_END();
}
