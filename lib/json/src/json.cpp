#include "json/json.h"

#include <string.h>

namespace lunok {
namespace json {
namespace {

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Position of the value that follows "key" : , or len when the key is not there.
// A key only counts when it is a quoted string immediately followed by ':', so a
// key name appearing inside a value cannot be mistaken for a key.
size_t find_value(const char* text, size_t len, const char* key) {
  const size_t key_len = strlen(key);
  size_t i = 0;
  while (i < len) {
    if (text[i] != '"') {
      ++i;
      continue;
    }
    const size_t start = i + 1;
    if (start + key_len < len && memcmp(text + start, key, key_len) == 0 &&
        text[start + key_len] == '"') {
      size_t j = start + key_len + 1;
      while (j < len && is_space(text[j])) ++j;
      if (j < len && text[j] == ':') {
        ++j;
        while (j < len && is_space(text[j])) ++j;
        return j;
      }
    }
    // Not our key: skip to the closing quote so a value cannot match.
    ++i;
    while (i < len && text[i] != '"') {
      if (text[i] == '\\' && i + 1 < len) ++i;
      ++i;
    }
    ++i;
  }
  return len;
}

// **The digits of a `\u` escape**: the four hex digits that follow the `u`, or false when they are not four.
bool four_hex(const char* text, size_t len, size_t at, uint32_t& out) {
  if (at + 4 > len) return false;
  uint32_t value = 0;
  for (size_t i = 0; i < 4; ++i) {
    const char c = text[at + i];
    uint32_t digit = 0xFF;
    if (c >= '0' && c <= '9') digit = static_cast<uint32_t>(c - '0');
    if (c >= 'a' && c <= 'f') digit = static_cast<uint32_t>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') digit = static_cast<uint32_t>(c - 'A' + 10);
    if (digit > 0xF) return false;
    value = (value << 4) | digit;
  }
  out = value;
  return true;
}

// **A code point as a letter of UTF-8**: one byte below 0x80, two below 0x800, three below 0x10000 and four above.
size_t utf8_of(uint32_t cp, char* out) {
  if (cp < 0x80) {
    out[0] = static_cast<char>(cp);
    return 1;
  }
  if (cp < 0x800) {
    out[0] = static_cast<char>(0xC0 | (cp >> 6));
    out[1] = static_cast<char>(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = static_cast<char>(0xE0 | (cp >> 12));
    out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out[2] = static_cast<char>(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = static_cast<char>(0xF0 | (cp >> 18));
  out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
  out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
  out[3] = static_cast<char>(0x80 | (cp & 0x3F));
  return 4;
}

// **One escape, and the bytes it is worth** (26/12/2026): a service that writes its JSON with the ASCII of the document
// escapes every letter outside it — `\u00e9` for `é`, and an emoji as the two surrogates of a pair —, and a reader that
// left the `u` and the four digits behind gave a word of hex in the middle of the answer. `i` comes in at the letter
// after the backslash and comes out past what the escape takes. **The others are the ones the system already knew**:
// `\n`, `\t`, `\r`, `\b`, `\f`, `\"`, `\\` and `\/`.
size_t one_escape(const char* text, size_t len, size_t& i, char bytes[4]) {
  const char letter = text[i];
  switch (letter) {
    case 'n':
      ++i;
      bytes[0] = '\n';
      return 1;
    case 't':
      ++i;
      bytes[0] = '\t';
      return 1;
    case 'r':
      ++i;
      bytes[0] = '\r';
      return 1;
    case 'b':
      ++i;
      bytes[0] = '\b';
      return 1;
    case 'f':
      ++i;
      bytes[0] = '\f';
      return 1;
    case 'u': {
      uint32_t cp = 0;
      if (!four_hex(text, len, i + 1, cp)) {
        ++i;
        bytes[0] = 'u';
        return 1;
      }
      i += 5;
      // **A letter of four bytes is two code units**: a high surrogate is only a letter with the low one that follows
      // it, and half of a letter is worse than the hex it was.
      if (cp >= 0xD800 && cp <= 0xDBFF && i + 5 < len && text[i] == '\\' && text[i + 1] == 'u') {
        uint32_t low = 0;
        if (four_hex(text, len, i + 2, low) && low >= 0xDC00 && low <= 0xDFFF) {
          cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
          i += 6;
        }
      }
      // **A lone surrogate is not a letter** (28/12/2026): the service broke the pair, and three bytes of it would be
      // UTF-8 that no reader accepts, so what goes out is the replacement character (docs/30).
      if (cp >= 0xD800 && cp <= 0xDFFF) return utf8_of(0xFFFD, bytes);
      return utf8_of(cp, bytes);
    }
    default:
      ++i;
      bytes[0] = letter;
      return 1;
  }
}

// **The bytes of the string value of `key`**, in the order they are decoded: the reader above returns where the value
// starts, or `len` when the key is not there.
bool the_string_value(const char* text, size_t len, const char* key, size_t& at) {
  if (text == nullptr || key == nullptr) return false;
  at = find_value(text, len, key);
  if (at >= len || text[at] != '"') return false;
  ++at;
  return true;
}

}  // namespace

bool get_string_with(const char* text, size_t len, const char* key, StringSink sink, void* ctx) {
  size_t i = 0;
  if (!the_string_value(text, len, key, i)) return false;
  while (i < len && text[i] != '"') {
    char bytes[4];
    size_t count = 1;
    if (text[i] == '\\' && i + 1 < len) {
      ++i;
      count = one_escape(text, len, i, bytes);
    } else {
      bytes[0] = text[i];
      ++i;
    }
    if (sink != nullptr) sink(ctx, bytes, count);
  }
  return true;
}

bool get_string(const char* text, size_t len, const char* key, char* out, size_t out_cap) {
  if (text == nullptr || key == nullptr || out == nullptr || out_cap == 0) return false;
  size_t i = 0;
  if (!the_string_value(text, len, key, i)) return false;
  size_t used = 0;
  while (i < len && text[i] != '"') {
    char bytes[4];
    size_t count = 1;
    if (text[i] == '\\' && i + 1 < len) {
      ++i;
      count = one_escape(text, len, i, bytes);
    } else {
      bytes[0] = text[i];
      ++i;
    }
    for (size_t k = 0; k < count; ++k) {
      if (used + 1 < out_cap) out[used++] = bytes[k];
    }
  }
  out[used] = '\0';
  return true;
}

// **An element of a list, read from one place** (1.0.0): the two readers of this file —the one that fills a table of names
// and the one that joins them into a word— walk the same items, so the escapes are read here and once. `i` comes in at the
// opening quote and comes out past the closing one; `cut` says the item did not fit, which refuses the whole list because a
// name cut in half never matches. False when the list ended before the quote did.
bool read_an_item(const char* text, size_t len, size_t& i, char* item, size_t cap, bool& cut) {
  cut = false;
  if (i >= len || text[i] != '"') return false;
  ++i;
  size_t used = 0;
  while (i < len && text[i] != '"') {
    char bytes[4];
    size_t count = 1;
    if (text[i] == '\\' && i + 1 < len) {
      ++i;
      count = one_escape(text, len, i, bytes);  // the same escapes as a value of its own, `\uXXXX` included
    } else {
      bytes[0] = text[i];
      ++i;
    }
    for (size_t k = 0; k < count; ++k) {
      if (used + 1 >= cap) {
        cut = true;
      } else {
        item[used++] = bytes[k];
      }
    }
  }
  if (i >= len) return false;  // the item was never closed
  item[used] = '\0';
  ++i;  // past the closing quote
  return true;
}

Strings get_strings(const char* text, size_t len, const char* key, char out[][kStringItemCap], size_t max,
                    uint32_t& count, uint32_t* total) {
  count = 0;
  if (total != nullptr) *total = 0;
  if (text == nullptr || key == nullptr || out == nullptr) return Strings::kAbsent;
  size_t i = find_value(text, len, key);
  if (i >= len) return Strings::kAbsent;
  if (text[i] != '[') return Strings::kNotArray;
  ++i;

  // **The list is walked whole even when it does not fit** (0.88.11): past `max` the items are counted and thrown away
  // instead of ending the walk there, because how many there are is the difference between "this manifest does not say
  // which boards it runs on" and "it names nine and this system carries eight". **The first thing that goes wrong is
  // what is said**, in the order of the document (docs/40, docs/75).
  uint32_t seen = 0;
  Strings reason = Strings::kOk;
  while (i < len) {
    while (i < len && (is_space(text[i]) || text[i] == ',')) ++i;
    if (i >= len) break;
    if (text[i] == ']') {
      count = (seen < max) ? seen : static_cast<uint32_t>(max);
      if (total != nullptr) *total = seen;
      return reason;
    }
    if (text[i] != '"') return Strings::kUnclosed;

    // **One item, with the same escapes as a plain string**: an item that does not fit refuses the whole list, because a
    // board name cut in half would never match (docs/40).
    char item[kStringItemCap];
    bool cut = false;
    if (!read_an_item(text, len, i, item, sizeof(item), cut)) {
      return (reason != Strings::kOk) ? reason : Strings::kUnclosed;
    }
    const size_t used = strlen(item);
    if (cut && reason == Strings::kOk) reason = Strings::kItemTooLong;
    if (used == 0 && reason == Strings::kOk) reason = Strings::kEmptyItem;
    if (seen < max) {
      memcpy(out[seen], item, used + 1);
    } else if (reason == Strings::kOk) {
      reason = Strings::kTooMany;
    }
    ++seen;
  }
  return Strings::kUnclosed;  // the array was never closed
}

Strings get_names(const char* text, size_t len, const char* key, char* out, size_t cap, uint32_t* count) {
  if (out == nullptr || cap == 0) return Strings::kAbsent;
  out[0] = '\0';
  if (count != nullptr) *count = 0;
  if (text == nullptr || key == nullptr) return Strings::kAbsent;
  size_t i = find_value(text, len, key);
  if (i >= len) return Strings::kAbsent;
  if (text[i] != '[') return Strings::kNotArray;
  ++i;

  // **The names go into one word, separated by commas** (1.0.0): the reader of a manifest that only has to ask "is this
  // one in it" pays one block of a hundred and twenty-eight bytes instead of a table of sixteen names, and the manifest is
  // one of them at a time (docs/40, docs/75).
  size_t used = 0;
  uint32_t seen = 0;
  Strings reason = Strings::kOk;
  while (i < len) {
    while (i < len && (is_space(text[i]) || text[i] == ',')) ++i;
    if (i >= len) break;
    if (text[i] == ']') {
      if (count != nullptr) *count = seen;
      return reason;
    }
    if (text[i] != '"') return Strings::kUnclosed;
    char item[kStringItemCap];
    bool cut = false;
    if (!read_an_item(text, len, i, item, sizeof(item), cut)) {
      return (reason != Strings::kOk) ? reason : Strings::kUnclosed;
    }
    const size_t one = strlen(item);
    if (cut && reason == Strings::kOk) reason = Strings::kItemTooLong;
    if (one == 0 && reason == Strings::kOk) reason = Strings::kEmptyItem;
    if (used + one + (seen > 0 ? 1 : 0) + 1 > cap) {
      if (reason == Strings::kOk) reason = Strings::kTooMany;
    } else {
      if (seen > 0) out[used++] = ',';
      memcpy(out + used, item, one);
      used += one;
      out[used] = '\0';
    }
    ++seen;
  }
  return Strings::kUnclosed;  // the array was never closed
}

bool get_int(const char* text, size_t len, const char* key, long& out) {
  if (text == nullptr || key == nullptr) return false;
  size_t i = find_value(text, len, key);
  if (i >= len) return false;

  bool negative = false;
  if (text[i] == '-') {
    negative = true;
    ++i;
  }
  if (i >= len || text[i] < '0' || text[i] > '9') return false;

  long value = 0;
  while (i < len && text[i] >= '0' && text[i] <= '9') {
    value = value * 10 + (text[i] - '0');
    ++i;
  }
  out = negative ? -value : value;
  return true;
}

// **A word and not a prefix of one** (0.153.0): `trueish` is not `true`, and a value that is not a boolean is refused
// instead of being read as one — the caller that wants to know whether a manifest says it is a launcher has to be able
// to tell "it says false" from "it says nothing this layer understands" (docs/40).
bool ends_the_word(const char* text, size_t len, size_t i) {
  if (i >= len) return true;
  const char c = text[i];
  return c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool has_key(const char* text, size_t len, const char* key) {
  if (text == nullptr || key == nullptr) return false;
  return find_value(text, len, key) < len;
}

bool get_bool(const char* text, size_t len, const char* key, bool& out) {
  if (text == nullptr || key == nullptr) return false;
  const size_t i = find_value(text, len, key);
  if (i >= len) return false;
  if (i + 4 <= len && memcmp(text + i, "true", 4) == 0 && ends_the_word(text, len, i + 4)) {
    out = true;
    return true;
  }
  if (i + 5 <= len && memcmp(text + i, "false", 5) == 0 && ends_the_word(text, len, i + 5)) {
    out = false;
    return true;
  }
  return false;
}

}  // namespace json
}  // namespace lunok
