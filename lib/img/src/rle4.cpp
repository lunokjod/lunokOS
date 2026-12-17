// **The four-bit RLE picture of the shaded tile packs** (docs/30): `RLE4`, the width and the height as two
// little-endian words, and then the rows. It extends the `RLE2` idea to the sixteen levels of the glass:
// the colour is four bits and the transparency is its own run. A row is 0 (all transparent), 1 (same as the
// row before) or 2 followed by tokens until the zero token. A token has a run of one to fifteen in its high
// nibble and a level of zero to fifteen in its low nibble; a token whose high nibble is zero is a transparent
// run of one to fourteen, and `0x0F` followed by a byte is a transparent run of one to two hundred and
// fifty-five. Trailing transparent pixels are left out because the row ends at its width.
#include <string.h>

#include "img_private.h"

namespace img {
namespace detail {
namespace {

const uint32_t kRle4Header = 8;

// A run of equal levels fills whole bytes at a time; the old loop touched a nibble per pixel.
void fill_level(uint8_t* bytes, uint32_t at, uint32_t count, uint8_t level) {
  if (count == 0) return;
  level = static_cast<uint8_t>(level & 0x0Fu);
  if ((at & 1u) != 0) {
    uint8_t& byte = bytes[at >> 1];
    byte = static_cast<uint8_t>((byte & 0xF0u) | level);
    ++at;
    --count;
    if (count == 0) return;
  }
  const uint32_t whole = count >> 1;
  if (whole > 0) {
    memset(bytes + (at >> 1), static_cast<int>((level << 4) | level), whole);
    at += whole << 1;
    count -= whole << 1;
  }
  if (count > 0) {
    uint8_t& byte = bytes[at >> 1];
    byte = static_cast<uint8_t>((byte & 0x0Fu) | (level << 4));
  }
}

}  // namespace

Status rle4_info(const uint8_t* data, uint32_t len, Info& out) {
  if (data == nullptr || len < kRle4Header || memcmp(data, "RLE4", 4) != 0) return kUnknown;

  const uint16_t width = static_cast<uint16_t>(data[4] | (data[5] << 8));
  const uint16_t height = static_cast<uint16_t>(data[6] | (data[7] << 8));
  if (width == 0 || height == 0) return kBadData;
  if (width > kMaxSide || height > kMaxSide) return kUnsupported;

  out.format = "RLE4";
  out.width = width;
  out.height = height;
  out.depth = 4;
  return kOk;
}

uint32_t rle4_scratch(const uint8_t* data, uint32_t len) {
  (void)data;
  (void)len;
  // The current row and its mask, and the previous row and its mask for a repeated row.
  return 4u * kRowBytes;
}

Status decode_rle4(const uint8_t* data, uint32_t len, const RowSink& sink, uint8_t* scratch, uint32_t cap,
                   const RowSink* mask) {
  Info info;
  const Status status = rle4_info(data, len, info);
  if (status != kOk) return status;
  if (scratch == nullptr || cap < 4u * kRowBytes) return kNoRoom;

  const uint32_t stride = row_bytes(info.width);
  uint8_t* packed = scratch;
  uint8_t* mask_row = scratch + kRowBytes;
  uint8_t* previous = scratch + 2u * kRowBytes;
  uint8_t* previous_mask = scratch + 3u * kRowBytes;
  Cursor cursor(data, len, kRle4Header);

  for (uint16_t y = 0; y < info.height; ++y) {
    uint8_t flag = 0;
    if (!cursor.u8(flag)) return kTruncated;
    if (flag == 0) {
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
        if ((token & 0xF0u) != 0) {
          const uint32_t run = static_cast<uint32_t>(token >> 4);
          const uint8_t level = static_cast<uint8_t>(token & 0x0Fu);
          if (run > static_cast<uint32_t>(info.width) - x) return kBadData;
          fill_level(packed, x, run, level);
          fill_level(mask_row, x, run, 15);
          x += run;
        } else {
          uint32_t run = static_cast<uint32_t>(token);
          if (token == 0x0Fu) {
            uint8_t length = 0;
            if (!cursor.u8(length)) return kTruncated;
            if (length == 0) return kBadData;
            run = static_cast<uint32_t>(length);
          }
          if (run > static_cast<uint32_t>(info.width) - x) return kBadData;
          x += run;
        }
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
