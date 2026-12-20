// **The two-bit RLE picture of the tile pack** (docs/30): `RLE2`, the width and the height as two little-endian
// words, and then the rows. It is the format `tools/make_dungeon_o_clock_tiles.py` writes into `TPK2` packs: a
// pixel is two bits (0 transparent, 1 ink, 2 paper), a row is 0 (all transparent), 1 (same as the row before) or
// 2 followed by runs until the zero token. A run byte carries the two-bit code in its top bits and a count of
// one to sixty-three in its six low bits; a longer run is more tokens.
#include <string.h>

#include "img_private.h"
#include "lz4/lz4.h"

namespace img {
namespace detail {

const uint32_t kRle2Header = 8;

// **The atlas the pack compresses** (docs/30): an `RLE2` picture inside an LZ4 block. The header is twelve
// bytes — the magic `LZ4A`, the size the block unpacks to and the width and height of the picture — so the
// reader knows the memory to ask for and the size of the crop before unpacking, as the seven bytes of
// `lib/rle` do.
const uint32_t kLz4aHeader = 12;
const uint32_t kLz4aPlainMax = 1u << 20;

bool lz4a_header(const uint8_t* data, uint32_t len, uint32_t& plain, uint16_t& width, uint16_t& height) {
  if (data == nullptr || len < kLz4aHeader || memcmp(data, "LZ4A", 4) != 0) return false;
  plain = static_cast<uint32_t>(data[4]) | (static_cast<uint32_t>(data[5]) << 8) |
          (static_cast<uint32_t>(data[6]) << 16) | (static_cast<uint32_t>(data[7]) << 24);
  width = static_cast<uint16_t>(data[8] | (data[9] << 8));
  height = static_cast<uint16_t>(data[10] | (data[11] << 8));
  return plain >= kRle2Header && plain <= kLz4aPlainMax && width > 0 && height > 0;
}

Status lz4a_info(const uint8_t* data, uint32_t len, Info& out) {
  uint32_t plain = 0;
  uint16_t width = 0, height = 0;
  if (!lz4a_header(data, len, plain, width, height)) return kBadData;
  if (width > kMaxSide || height > kMaxSide) return kUnsupported;
  out.format = "RLE2";
  out.width = width;
  out.height = height;
  out.depth = 2;
  return kOk;
}

uint32_t lz4a_scratch(const uint8_t* data, uint32_t len) {
  uint32_t plain = 0;
  uint16_t width = 0, height = 0;
  if (!lz4a_header(data, len, plain, width, height)) return 0;
  // **The unpacked atlas and the four rows of the crop** (docs/75): the block unpacks into the scratch and
  // the crop decoder works in the piece after it.
  return aligned_at(plain) + rle2_scratch(data, len);
}

Status lz4a_unpack(const uint8_t* data, uint32_t len, uint8_t* scratch, uint32_t cap, uint32_t& plain) {
  uint16_t width = 0, height = 0;
  if (!lz4a_header(data, len, plain, width, height)) return kBadData;
  const uint32_t at = aligned_at(plain);
  if (scratch == nullptr || cap < at + rle2_scratch(data, len)) return kNoRoom;
  uint32_t written = 0;
  const lz4::Status got = lz4::block(data + kLz4aHeader, len - kLz4aHeader, scratch, plain, written);
  if (got == lz4::kNoRoom) return kNoRoom;
  if (got != lz4::kOk || written != plain) return kBadData;
  Info inside;
  if (rle2_info(scratch, plain, inside) != kOk) return kBadData;
  if (inside.width != width || inside.height != height) return kBadData;
  return kOk;
}

Status decode_lz4a(const uint8_t* data, uint32_t len, const RowSink& sink, uint8_t* scratch, uint32_t cap,
                   const RowSink* mask) {
  uint32_t plain = 0;
  const Status status = lz4a_unpack(data, len, scratch, cap, plain);
  if (status != kOk) return status;
  const uint32_t at = aligned_at(plain);
  return decode_rle2(scratch, plain, sink, scratch + at, cap - at, mask);
}

// A run of equal pixels fills whole bytes at a time; the old loop touched a nibble per pixel.
void rle2_fill_level(uint8_t* bytes, uint32_t at, uint32_t count, uint8_t level) {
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
          if (color == 1) rle2_fill_level(packed, x, run, 0);
          rle2_fill_level(mask_row, x, run, 15);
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

// **A sprite cut out of an RLE2 atlas** (docs/30): the rows of the atlas are walked from its top, and only the
// columns of the crop are kept, two rows of `(w + 1) / 2` bytes for the colour and as many for the mask. A
// repeated row copies the band of the row before, so the band is kept until the row is done, and the rectangles
// to erase are cleared from the band after the previous row has taken it, so a row that repeats still repeats
// the atlas and not the erased crop.
Status decode_rle2_crop(const uint8_t* data, uint32_t len, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                        const uint16_t* erase, uint8_t erase_count, const RowSink& sink, uint8_t* scratch,
                        uint32_t cap, const RowSink* mask) {
  if (data != nullptr && len >= 4 && memcmp(data, "LZ4A", 4) == 0) {
    uint32_t plain = 0;
    const Status unpacked = detail::lz4a_unpack(data, len, scratch, cap, plain);
    if (unpacked != kOk) return unpacked;
    const uint32_t at = detail::aligned_at(plain);
    data = scratch;
    len = plain;
    scratch += at;
    cap -= at;
  }
  Info atlas;
  const Status status = detail::rle2_info(data, len, atlas);
  if (status != kOk) return status;
  if (w == 0 || h == 0) return kBadData;
  if (static_cast<uint32_t>(x) + w > atlas.width || static_cast<uint32_t>(y) + h > atlas.height) return kBadData;
  if (scratch == nullptr || cap < 4u * detail::kRowBytes) return kNoRoom;

  const uint32_t band = (static_cast<uint32_t>(w) + 1u) / 2u;
  uint8_t* packed = scratch;
  uint8_t* mask_row = scratch + detail::kRowBytes;
  uint8_t* previous = scratch + 2u * detail::kRowBytes;
  uint8_t* previous_mask = scratch + 3u * detail::kRowBytes;
  detail::Cursor cursor(data, len, 8);

  for (uint16_t row = 0; row < atlas.height; ++row) {
    uint8_t flag = 0;
    if (!cursor.u8(flag)) return kTruncated;
    if (flag == 0) {
      memset(packed, 0xFF, band);
      memset(mask_row, 0x00, band);
    } else if (flag == 1) {
      if (row == 0) return kBadData;
      memcpy(packed, previous, band);
      memcpy(mask_row, previous_mask, band);
    } else if (flag == 2) {
      memset(packed, 0xFF, band);
      memset(mask_row, 0x00, band);
      uint32_t at = 0;
      for (;;) {
        uint8_t token = 0;
        if (!cursor.u8(token)) return kTruncated;
        if (token == 0) break;
        const uint8_t color = static_cast<uint8_t>(token >> 6);
        const uint32_t run = static_cast<uint32_t>(token & 0x3F);
        if (run == 0 || color > 2) return kBadData;
        if (run > static_cast<uint32_t>(atlas.width) - at) return kBadData;
        if (color != 0) {
          const uint32_t lo = (at < x) ? x : at;
          uint32_t hi = at + run;
          if (hi > static_cast<uint32_t>(x) + w) hi = static_cast<uint32_t>(x) + w;
          if (lo < hi) {
            if (color == 1) detail::rle2_fill_level(packed, lo - x, hi - lo, 0);
            detail::rle2_fill_level(mask_row, lo - x, hi - lo, 15);
          }
        }
        at += run;
      }
      if ((w & 1u) != 0) {
        packed[band - 1] &= 0xF0;
        mask_row[band - 1] &= 0xF0;
      }
    } else {
      return kBadData;
    }
    memcpy(previous, packed, band);
    memcpy(previous_mask, mask_row, band);
    if (row < y || row >= static_cast<uint32_t>(y) + h) continue;
    for (uint8_t i = 0; i < erase_count && erase != nullptr; ++i) {
      const uint16_t ex = erase[i * 4u + 0u];
      const uint16_t ey = erase[i * 4u + 1u];
      const uint16_t ew = erase[i * 4u + 2u];
      const uint16_t eh = erase[i * 4u + 3u];
      if (row < ey || row >= static_cast<uint32_t>(ey) + eh) continue;
      const uint32_t lo = (ex < x) ? x : ex;
      uint32_t hi = static_cast<uint32_t>(ex) + ew;
      if (hi > static_cast<uint32_t>(x) + w) hi = static_cast<uint32_t>(x) + w;
      if (lo < hi) {
        detail::rle2_fill_level(mask_row, lo - x, hi - lo, 0);
        detail::rle2_fill_level(packed, lo - x, hi - lo, 15);
      }
    }
    const uint16_t out_y = static_cast<uint16_t>(row - y);
    if (mask != nullptr) mask->write(mask->ctx, out_y, mask_row);
    sink.write(sink.ctx, out_y, packed);
  }
  return kOk;
}

}  // namespace img
