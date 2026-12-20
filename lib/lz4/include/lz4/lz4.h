// **The LZ4 block format, read back** (docs/70): a stream of sequences, each one a token byte whose high
// nibble is the count of literals that follow and whose low nibble is the count of the match minus four
// (fifteen in a nibble means that 255-valued bytes carry the rest), then the literals, a two-byte
// little-endian offset back into what has already come out and the match. The last sequence has literals
// only. **A block has no header and no checksum**: the caller knows how many bytes it unpacks to (the
// atlas of a pack says it) and the window is the output it has already written, so nothing here allocates.
//
// What is here is only the decompressor: a board that reads does not compress, and the atlases are packed
// by `tools/make_dungeon_o_clock_tiles.py` on the host (`tools/lz4_block.py`).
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

}  // namespace lz4

#endif  // LUNOK_LZ4_LZ4_H
