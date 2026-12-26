// **The LZ4 block format, both ways** (docs/70, docs/75): the reference decompressor and a greedy
// compressor, with no allocation of its own — the window is the caller's output and the table of the
// compressor is the caller's scratch. A sequence that says more than there is, or copies from before
// the first byte of the output, is refused with its word.
#include "lz4/lz4.h"

#include <string.h>

namespace lz4 {

namespace {

bool need(const uint32_t at, const uint32_t len, const uint32_t bytes) {
  return at <= len && bytes <= len - at;
}

const uint32_t kMatchLimit = 12;  // a match never starts closer than this to the end of the block
const uint32_t kLastLiterals = 5; // and the last five bytes are always literals
const uint32_t kEmptySlot = 0xFFFFu;
const uint32_t kTableBits = 9;    // 2 ** 9 == kTableWords
static_assert(kTableWords == (1u << kTableBits), "the hash table and its bits do not match");

uint32_t read32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint32_t hash_of(const uint8_t* p) { return (read32(p) * 2654435761u) >> (32 - kTableBits); }

struct Sink {
  uint8_t* out;
  uint32_t cap;
  uint32_t at;

  bool room(uint32_t bytes) const { return at <= cap && bytes <= cap - at; }
  void byte(uint8_t b) { out[at++] = b; }
  void le16(uint32_t v) {
    out[at++] = static_cast<uint8_t>(v & 0xFF);
    out[at++] = static_cast<uint8_t>((v >> 8) & 0xFF);
  }
  void bytes_of(const uint8_t* p, uint32_t n) { memcpy(out + at, p, n); at += n; }
};

// The bytes that carry a length of fifteen or more: `len - 15` as 255-value steps and one last byte.
uint32_t extra_len_bytes(uint32_t len, uint32_t floor) {
  if (len < floor) return 0;
  return 1 + (len - floor) / 255;
}

void put_extra_len(Sink& s, uint32_t len, uint32_t floor) {
  len -= floor;
  while (len >= 255) {
    s.byte(255);
    len -= 255;
  }
  s.byte(static_cast<uint8_t>(len));
}

}  // namespace

uint32_t bound(uint32_t in_len) { return in_len + in_len / 255 + 16; }

Status compress(const uint8_t* in, uint32_t in_len, uint8_t* out, uint32_t cap, uint16_t* table, uint32_t& written) {
  written = 0;
  if (in == nullptr || out == nullptr || table == nullptr) return kBadData;
  if (in_len > kMaxPlain) return kBadData;
  for (uint32_t i = 0; i < kTableWords; ++i) table[i] = static_cast<uint16_t>(kEmptySlot);
  Sink s{out, cap, 0};
  if (in_len == 0) {
    if (!s.room(1)) return kNoRoom;
    s.byte(0);
    written = s.at;
    return kOk;
  }

  uint32_t anchor = 0;
  uint32_t i = 0;
  const uint32_t limit_end = (in_len > kLastLiterals) ? in_len - kLastLiterals : 0;
  while (in_len > kMatchLimit && i + kMatchLimit <= in_len) {
    const uint32_t h = hash_of(in + i);
    const uint32_t candidate = table[h];
    table[h] = static_cast<uint16_t>(i);
    if (candidate == kEmptySlot || candidate >= i || in[candidate] != in[i] || in[candidate + 1] != in[i + 1] ||
        in[candidate + 2] != in[i + 2] || in[candidate + 3] != in[i + 3]) {
      ++i;
      continue;
    }
    uint32_t match = 4;
    while (i + match < limit_end && in[candidate + match] == in[i + match]) ++match;
    const uint32_t literals = i - anchor;
    const uint32_t code = match - 4;
    const uint32_t needed = 1 + extra_len_bytes(literals, 15) + literals + 2 + extra_len_bytes(code, 15);
    if (!s.room(needed)) return kNoRoom;
    const uint32_t token_literals = (literals < 15) ? literals : 15;
    const uint32_t token_match = (code < 15) ? code : 15;
    s.byte(static_cast<uint8_t>((token_literals << 4) | token_match));
    if (literals >= 15) put_extra_len(s, literals, 15);
    s.bytes_of(in + anchor, literals);
    s.le16(i - candidate);
    if (code >= 15) put_extra_len(s, code, 15);
    i += match;
    anchor = i;
    if (i >= 2) table[hash_of(in + i - 2)] = static_cast<uint16_t>(i - 2);
  }

  const uint32_t literals = in_len - anchor;
  const uint32_t needed = 1 + extra_len_bytes(literals, 15) + literals;
  if (!s.room(needed)) return kNoRoom;
  s.byte(static_cast<uint8_t>(((literals < 15) ? literals : 15) << 4));
  if (literals >= 15) put_extra_len(s, literals, 15);
  s.bytes_of(in + anchor, literals);
  written = s.at;
  return kOk;
}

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
