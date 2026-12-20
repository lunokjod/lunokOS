// **The LZ4 block format, read back** (docs/70): the reference loop and nothing else — no table, no
// allocation, the window is the output the caller gave. A sequence that says more than there is, or copies
// from before the first byte of the output, is refused with its word.
#include "lz4/lz4.h"

#include <string.h>

namespace lz4 {

namespace {

bool need(const uint32_t at, const uint32_t len, const uint32_t bytes) {
  return at <= len && bytes <= len - at;
}

}  // namespace

Status block(const uint8_t* in, uint32_t in_len, uint8_t* out, uint32_t cap, uint32_t& written) {
  written = 0;
  if (in == nullptr || out == nullptr) return kBadData;
  if (in_len == 0) return kTruncated;
  uint32_t at = 0;
  uint32_t put = 0;
  for (;;) {
    if (at >= in_len) return kTruncated;
    const uint8_t token = in[at++];
    uint32_t literals = token >> 4;
    if (literals == 15) {
      uint8_t extra = 0;
      do {
        if (!need(at, in_len, 1)) return kTruncated;
        extra = in[at++];
        literals += extra;
      } while (extra == 255);
    }
    if (literals > in_len - at) return kTruncated;
    if (literals > cap - put) return kNoRoom;
    memcpy(out + put, in + at, literals);
    at += literals;
    put += literals;
    if (at >= in_len) break;
    if (!need(at, in_len, 2)) return kTruncated;
    const uint32_t offset = static_cast<uint32_t>(in[at]) | (static_cast<uint32_t>(in[at + 1]) << 8);
    at += 2;
    if (offset == 0 || offset > put) return kBadData;
    uint32_t match = token & 0x0F;
    if (match == 15) {
      uint8_t extra = 0;
      do {
        if (!need(at, in_len, 1)) return kTruncated;
        extra = in[at++];
        match += extra;
      } while (extra == 255);
    }
    match += 4;
    if (match > cap - put) return kNoRoom;
    uint8_t* dst = out + put;
    const uint8_t* src = dst - offset;
    for (uint32_t i = 0; i < match; ++i) dst[i] = src[i];
    put += match;
  }
  written = put;
  return kOk;
}

}  // namespace lz4
