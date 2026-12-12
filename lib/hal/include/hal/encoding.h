// **Els noms dels fitxers, en les dues llengües que parlen el sistema i el disc** (1.1.71, l'amo: *«problemes de codificació en el
// nom dels arxius… accents mal interpretats, veig que passa amb l'SD»*).
//
// Les pàgines d'aquest sistema escriuen **Latin-1**: una lletra amb accent és un byte, i el joc de caràcters és tot el 0x00-0xFF. La
// targeta SD, en canvi, es llig pel VFS de l'IDF amb la seua API en **UTF-8** (`CONFIG_FATFS_API_ENCODING_UTF_8`), que és el que fa
// que un nom escrit a l'ordinador es veja bé a la targeta. Entre les dues coses hi ha estes dos funcions i prou: el que el sistema
// vol obrir es diu en UTF-8, i el que el disc torna es torna a dir en Latin-1. Els ASCII no canvien en cap de les dues (docs/30, docs/70).
#ifndef LUNOK_HAL_ENCODING_H
#define LUNOK_HAL_ENCODING_H

#include <stddef.h>

namespace hal {

// Latin-1 to UTF-8. Answers the bytes written and zero when the output does not fit, o sigui que un camí massa llarg és un camí que
// no s'obre i no un nom tallat.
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

// UTF-8 to Latin-1: a point that does not fit in a byte is a `?` and not a name broken in the middle, perquè un nom que es pot
// llegir i no obrir és millor que un nom que no es pot ni anomenar.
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
      // **Un caràcter de quatre bytes és un sol caràcter**: si no es mengen els quatre, cada byte de darrere es torna a llegir i un
      // emoji ix com quatre signes d'interrogació en lloc d'un (vist al cas de `test_disk`, docs/70).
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
