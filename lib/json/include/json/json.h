// Pull-style JSON helpers.
//
// There is no document tree here on purpose: a manifest is read to get four keys,
// and building a tree to look at four keys costs RAM we do not have (docs/75).
#ifndef LUNOK_JSON_JSON_H
#define LUNOK_JSON_JSON_H

#include <stddef.h>
#include <stdint.h>

namespace lunok {
namespace json {

// Finds "key" in the object in text and copies its string value into out.
// The escapes \n, \t, \r, \b, \f, \", \\ and \uXXXX are translated —the code point goes out as UTF-8, and a pair
// of surrogates as the letter they are— (26/12/2026). Returns false if the key is absent, is not a string, or does
// not fit.
bool get_string(const char* text, size_t len, const char* key, char* out, size_t out_cap);

// **The same value, handed over in pieces and with no ceiling** (26/12/2026): the answer of a language model is a
// paragraph —two kilobytes is a paragraph and a sentence cut is not an answer— so whoever asks gives a function that
// takes the bytes as they are decoded instead of a buffer of a size chosen here (docs/30, docs/75). `get_string` is
// this reader with a buffer that stops when it is full.
typedef void (*StringSink)(void* ctx, const char* bytes, size_t count);
bool get_string_with(const char* text, size_t len, const char* key, StringSink sink, void* ctx);

// One item of a string array, and how many fit. The arrays a manifest carries are
// short lists —the boards an app runs on— and are read into fixed storage that the
// caller owns (docs/75).
const size_t kStringItemCap = 24;

// **Why a list of strings was not read** (0.88.11): a caller that says something to a person has to be able to say
// which of these it was —a manifest that names nine boards is not a manifest that names none, and telling the person
// the wrong one is a lie about their own file— (docs/40, docs/75).
enum class Strings : uint8_t {
  kOk,
  kAbsent,       // there is no such key
  kNotArray,     // the key is there and its value is not a list
  kUnclosed,     // the list, or an item of it, never closes
  kEmptyItem,    // an item is empty and names nothing
  kItemTooLong,  // an item does not fit in kStringItemCap
  kTooMany,      // the list is longer than the caller's storage
};

// Finds "key" and copies the strings of the array under it into out, up to max of them, and says how many were copied.
// **The list is walked whole even when it does not fit**: `total`, when the caller wants it, is how many the list has,
// which is what tells "it does not say" from "it says more than this system carries" (docs/40, docs/75).
Strings get_strings(const char* text, size_t len, const char* key, char out[][kStringItemCap], size_t max,
                    uint32_t& count, uint32_t* total = nullptr);

// **The same list, joined into one word with commas between the names** (1.0.0): a manifest that only asks "is this
// name in it" —the globals an app asks of the machine— pays one block of a hundred and twenty-eight bytes instead of a
// table, and the two readers of a list walk the same items (docs/40, docs/75). `count`, when the caller wants it, is how
// many names the list has; a list that does not fit in `cap` is `kTooMany`, and what did fit is still in `out`.
Strings get_names(const char* text, size_t len, const char* key, char* out, size_t cap, uint32_t* count = nullptr);

// Same for a number with no fractional part.
bool get_int(const char* text, size_t len, const char* key, long& out);

// **And for `true` or `false`** (0.153.0): a manifest says `"launcher": true` and that is a boolean, not a word and not
// a number —reading it as either would be this layer guessing what the writer meant—. False when the key is absent or
// its value is neither of the two words, so a manifest that writes `"launcher": "yes"` is not silently a launcher
// (docs/40).
bool get_bool(const char* text, size_t len, const char* key, bool& out);

// **Whether the key is there at all** (0.153.0): `get_bool` answers false for "it says nothing" and for "it says
// something that is not a boolean", and a caller that has to say which of the two to a person needs this one
// (docs/40).
bool has_key(const char* text, size_t len, const char* key);

}  // namespace json
}  // namespace lunok

#endif  // LUNOK_JSON_JSON_H
