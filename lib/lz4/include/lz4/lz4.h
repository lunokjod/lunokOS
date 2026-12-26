// **The LZ4 block format, both ways** (docs/70, docs/75): a stream of sequences, each one a token byte whose high
// nibble is the count of literals that follow and whose low nibble is the count of the match minus four
// (fifteen in a nibble means that 255-valued bytes carry the rest), then the literals, a two-byte
// little-endian offset back into what has already come out and the match. The last sequence has literals
// only. **A block has no header and no checksum**: the caller knows how many bytes it unpacks to (the
// atlas of a pack says it, a session says it in its own header) and the window is the output it has
// already written, so nothing here allocates.
//
// The decompressor is the reference loop. The compressor (1.2.16) is the greedy one with a table of
// positions the caller lends: it is what writes the session blocks to the disk.
#ifndef LUNOK_LZ4_LZ4_H
#define LUNOK_LZ4_LZ4_H

#include <stdint.h>

namespace lz4 {

// **What came out of it**, and the reason when nothing did. A plain enum like the ones of `inflate` and
// the rest of the HAL (docs/70).
enum Status : uint8_t {
  kOk = 0,
  kTruncated,  // the block ended in the middle of a token, a length, an offset or the literals
  kBadData,    // a copy from before the start of what came out, or a zero offset
  kNoRoom,     // the output does not fit in what the caller gave
};

// **A raw LZ4 block**: `in_len` bytes into `out`, at most `cap`, and `written` says how many there are. The
// output is a different block from the input and its window is what has already been written there.
Status block(const uint8_t* in, uint32_t in_len, uint8_t* out, uint32_t cap, uint32_t& written);

// **The most `compress` writes for `in_len` bytes**: the bound of the format, `in_len + in_len / 255 + 16`.
uint32_t bound(uint32_t in_len);

// **The scratch the compressor needs**: `kTableWords` 16-bit positions. It is the caller's, so this
// library keeps no static bytes (docs/75).
constexpr uint32_t kTableWords = 512;

// **The most bytes a single block may carry here**: the positions and the offsets of the format fit in
// sixteen bits, and the all-ones word is the empty slot of the table.
constexpr uint32_t kMaxPlain = 65535;

// **A raw LZ4 block, compressed**: `in_len` bytes into `out`, at most `cap`, with `table` of
// `kTableWords` words. The answer is `kOk` with `written`, `kNoRoom` when the output does not fit, or
// `kBadData` for a null pointer or an input over `kMaxPlain`.
Status compress(const uint8_t* in, uint32_t in_len, uint8_t* out, uint32_t cap, uint16_t* table, uint32_t& written);

}  // namespace lz4

#endif  // LUNOK_LZ4_LZ4_H
