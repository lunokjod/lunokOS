// **The two-bit RLE picture of the tile pack** (docs/30): `RLE2`, the width and the height as two little-endian
// words, and then the rows. It is the format `tools/make_dungeon_o_clock_tiles.py` writes into `TPK2` packs: a
// pixel is two bits (0 transparent, 1 ink, 2 paper), a row is 0 (all transparent), 1 (same as the row before) or
// 2 followed by runs until the zero token. A run byte carries the two-bit code in its top bits and a count of
// one to sixty-three in its six low bits; a longer run is more tokens.
#include <string.h>

#include "img_private.h"

namespace img {
namespace detail {
namespace {

const uint32_t kRle2Header = 8;

// A run of equal pixels fills whole bytes at a time; the old loop touched a nibble per pixel.
void fill_level(uint8_t* bytes, uint32_t at, uint32_t count, uint8_t level) {
  if (count == 0) return;
  if ((at & 1u) != 0) {
    uint8_t& byte = bytes[at >> 1];
    if (level == 0) byte = static_cast<uint8_t>(byte & 0xF0);
    else byte = static_cast<uint8_t>(byte | 0x0F);
    ++at;
    --count;
    if (count == 0) return;
  }
  const uint32_t whole = count >> 1;
  if (whole > 0) {
    memset(bytes + (at >> 1), (level == 0) ? 0x00 : 0xFF, whole);
    at += whole << 1;
    count -= whole << 1;
  }
  if (count > 0) {
    uint8_t& byte = bytes[at >> 1];
    if (level == 0) byte = static_cast<uint8_t>(byte & 0x0F);
    else byte = static_cast<uint8_t>(byte | 0xF0);
  }
}

}  // namespace

Status rle2_info(const uint8_t* data, uint32_t len, Info& out) {
  if (data == nullptr || len < kRle2Header || memcmp(data, "RLE2", 4) != 0) return kUnknown;

  const uint16_t width = static_cast<uint16_t>(data[4] | (data[5] << 8));
  const uint16_t height = static_cast<uint16_t>(data[6] | (data[7] << 8));
  if (width == 0 || height == 0) return kBadData;
  if (width > kMaxSide || height > kMaxSide) return kUnsupported;

  out.format = "RLE2";
  out.width = width;
  out.height = height;
  out.depth = 2;
  return kOk;
}

uint32_t rle2_scratch(const uint8_t* data, uint32_t len) {
  (void)data;
  (void)len;
  // The current row and its mask, and the previous row and its mask for a repeated row.
  return 4u * kRowBytes;
}

Status decode_rle2(const uint8_t* data, uint32_t len, const RowSink& sink, uint8_t* scratch, uint32_t cap,
                   const RowSink* mask) {
  Info info;
  const Status status = rle2_info(data, len, info);
  if (status != kOk) return status;
  if (scratch == nullptr || cap < 4u * kRowBytes) return kNoRoom;

  const uint32_t stride = row_bytes(info.width);
  uint8_t* packed = scratch;
  uint8_t* mask_row = scratch + kRowBytes;
  uint8_t* previous = scratch + 2u * kRowBytes;
  uint8_t* previous_mask = scratch + 3u * kRowBytes;
  Cursor cursor(data, len, kRle2Header);

  for (uint16_t y = 0; y < info.height; ++y) {
    uint8_t flag = 0;
    if (!cursor.u8(flag)) return kTruncated;
    if (flag == 0) {
      // Paper in the colour row, absent in the mask: the caller that did not ask for a mask paints paper.
      memset(packed, 0xFF, stride);
      memset(mask_row, 0x00, stride);
    } else if (flag == 1) {
      if (y == 0) return kBadData;
      memcpy(packed, previous, stride);
      memcpy(mask_row, previous_mask, stride);
    } else if (flag == 2) {
      memset(packed, 0xFF, stride);
      memset(mask_row, 0x00, stride);
      uint32_t x = 0;
      for (;;) {
        uint8_t token = 0;
        if (!cursor.u8(token)) return kTruncated;
        if (token == 0) break;
        const uint8_t color = static_cast<uint8_t>(token >> 6);
        const uint32_t run = static_cast<uint32_t>(token & 0x3F);
        if (run == 0 || color > 2) return kBadData;
        if (run > static_cast<uint32_t>(info.width) - x) return kBadData;
        if (color != 0) {
          if (color == 1) fill_level(packed, x, run, 0);
          fill_level(mask_row, x, run, 15);
        }
        x += run;
      }
      if ((info.width & 1u) != 0) packed[stride - 1] &= 0xF0;
    } else {
      return kBadData;
    }
    if (mask != nullptr) mask->write(mask->ctx, y, mask_row);
    sink.write(sink.ctx, y, packed);
    memcpy(previous, packed, stride);
    memcpy(previous_mask, mask_row, stride);
  }

  return kOk;
}

}  // namespace detail
}  // namespace img
