// **The fields of a query, without asking for memory** (1.1.0): the server hands over "key=abc&size=vga" and this is the only
// place that walks it. A request that allocates would leave the heap in the hands of whoever is calling, and the caller here
// is a stranger on the network (docs/47, docs/75).
#include "hal/web.h"

#include <stdlib.h>
#include <string.h>

namespace hal {
namespace {

// **`%41` is an `A`** (docs/47): the values of a form arrive escaped and a filename with a space is `%20`. Nothing here turns
// a `+` into a space on purpose: the key of the camera is base64url and a `+` in it would mean the key, not a blank.
bool copy_unescaped(const char* from, size_t len, char* out, size_t cap) {
  if (cap == 0) return false;
  size_t at = 0;
  for (size_t i = 0; i < len;) {
    char c = from[i];
    if (c == '%' && i + 2 < len) {
      const char high = from[i + 1];
      const char low = from[i + 2];
      const int h = (high >= '0' && high <= '9') ? high - '0' : ((high >= 'A' && high <= 'F') ? high - 'A' + 10 : -1);
      const int l = (low >= '0' && low <= '9') ? low - '0' : ((low >= 'A' && low <= 'F') ? low - 'A' + 10 : -1);
      if (h >= 0 && l >= 0) {
        c = static_cast<char>((h << 4) | l);
        i += 3;
      } else {
        i += 1;
      }
    } else {
      i += 1;
    }
    if (at + 1 >= cap) return false;
    out[at++] = c;
  }
  out[at] = '\0';
  return true;
}

}  // namespace

bool web_query(const WebRequest& req, const char* name, char* out, size_t cap) {
  if (req.query == nullptr || name == nullptr || out == nullptr || cap == 0) return false;
  const size_t name_len = strlen(name);
  const char* at = req.query;
  while (*at != '\0') {
    const char* end = strchr(at, '&');
    const size_t part_len = (end != nullptr) ? static_cast<size_t>(end - at) : strlen(at);
    const char* equals = static_cast<const char*>(memchr(at, '=', part_len));
    if (equals != nullptr && static_cast<size_t>(equals - at) == name_len && strncmp(at, name, name_len) == 0) {
      const size_t value_len = part_len - name_len - 1;
      return copy_unescaped(equals + 1, value_len, out, cap);
    }
    if (end == nullptr) break;
    at = end + 1;
  }
  return false;
}

int32_t web_query_int(const WebRequest& req, const char* name, int32_t fallback, bool& found) {
  char text[16];
  found = web_query(req, name, text, sizeof text);
  if (!found) return fallback;
  char* stop = nullptr;
  const long value = strtol(text, &stop, 10);
  if (stop == text || (stop != nullptr && *stop != '\0')) {
    found = false;
    return fallback;
  }
  return static_cast<int32_t>(value);
}

bool web_field(const WebRequest& req, uint32_t index, char* name, size_t name_cap, char* value, size_t value_cap) {
  if (req.query == nullptr || name == nullptr || value == nullptr || name_cap == 0 || value_cap == 0) return false;
  const char* at = req.query;
  for (uint32_t seen = 0;;) {
    if (*at == '\0') return false;
    const char* end = strchr(at, '&');
    const size_t part_len = (end != nullptr) ? static_cast<size_t>(end - at) : strlen(at);
    const char* equals = static_cast<const char*>(memchr(at, '=', part_len));
    const size_t key_len = (equals != nullptr) ? static_cast<size_t>(equals - at) : part_len;
    if (seen == index) {
      if (key_len + 1 > name_cap) return false;
      memcpy(name, at, key_len);
      name[key_len] = '\0';
      if (equals == nullptr) {
        value[0] = '\0';
        return true;
      }
      const size_t value_len = part_len - key_len - 1;
      return copy_unescaped(equals + 1, value_len, value, value_cap);
    }
    ++seen;
    if (end == nullptr) return false;
    at = end + 1;
  }
}

}  // namespace hal
