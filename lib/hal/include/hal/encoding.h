// **The names of the files, in the two languages that the system and the disk speak** (1.1.71, the owner: *«encoding problems in the
// name of the files… accents misinterpreted, I see it happens with the SD»*).
//
// The pages of this system write **Latin-1**: a letter with an accent is one byte, and the character set is the whole 0x00-0xFF. The
// SD card, on the other hand, is read through the VFS of the IDF with its API in **UTF-8** (`CONFIG_FATFS_API_ENCODING_UTF_8`), which is what makes
// a name written on the computer look right on the card. Between the two things there are these two functions and that is it: what the system
// wants to open is said in UTF-8, and what the disk returns is said again in Latin-1. The ASCII ones do not change in either of the two (docs/30, docs/70).
#ifndef LUNOK_HAL_ENCODING_H
#define LUNOK_HAL_ENCODING_H

#include <stddef.h>

namespace hal {

// Latin-1 to UTF-8. Answers the bytes written and zero when the output does not fit, that is, a path that is too long is a path that
// does not open and not a name cut short.
inline size_t to_utf8(const char* in, char* out, size_t cap) {
  if (in == nullptr || out == nullptr || cap == 0) return 0;
  size_t used = 0;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(in); *p != 0; ++p) {
    const size_t need = (*p < 0x80) ? 1 : 2;
    if (used + need + 1 > cap) return 0;
    if (need == 1) {
      out[used++] = static_cast<char>(*p);
    } else {
      out[used++] = static_cast<char>(0xC0 | (*p >> 6));
      out[used++] = static_cast<char>(0x80 | (*p & 0x3F));
    }
  }
  out[used] = '\0';
  return used;
}

// UTF-8 to Latin-1: a point that does not fit in a byte is a `?` and not a name broken in the middle, because a name that can be
// read and not opened is better than a name that cannot even be named.
inline size_t to_latin(const char* in, char* out, size_t cap) {
  if (in == nullptr || out == nullptr || cap == 0) return 0;
  size_t used = 0;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(in); *p != 0;) {
    unsigned cp = *p;
    if (cp < 0x80) {
      ++p;
    } else if ((cp & 0xE0) == 0xC0 && p[1] != 0) {
      cp = ((cp & 0x1F) << 6) | (p[1] & 0x3F);
      p += 2;
    } else if ((cp & 0xF0) == 0xE0 && p[1] != 0 && p[2] != 0) {
      cp = ((cp & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
      p += 3;
    } else if ((cp & 0xF8) == 0xF0 && p[1] != 0 && p[2] != 0 && p[3] != 0) {
      // **A four-byte character is a single character**: if the four are not eaten, each byte behind is read again and an
      // emoji comes out as four question marks instead of one (seen in the `test_disk` case, docs/70).
      cp = 0x10000;
      p += 4;
    } else {
      ++p;
      cp = '?';
    }
    if (used + 1 >= cap) break;
    out[used++] = (cp <= 0xFF) ? static_cast<char>(cp) : '?';
  }
  out[used] = '\0';
  return used;
}

}  // namespace hal

#endif  // LUNOK_HAL_ENCODING_H
