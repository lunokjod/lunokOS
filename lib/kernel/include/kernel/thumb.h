// **The face of a picture: the thumbnail cache, made by the system** (0.192.38, the owner: *«the apps must not be the ones that make the
// thumbnails, but the system. Let it check whether there is a thumbnail and if there is not, it generates it. The apps have nothing to do»*).
//
// The format is the book cache's and not another (docs/46, C11): an `ICS1`, four bits per pixel, **beside the file,
// hidden and with its name inside** —`.<nom>.cache.ics`—, so whoever reads the folder has the face of the file without opening it.
// The three rules of the paper are kept: a cache that is there and is **whole** is not written, the space is asked **before** scaling, and
// a write that fails **erases** what it left (docs/30, docs/46, docs/70).
#ifndef LUNOK_KERNEL_THUMB_H
#define LUNOK_KERNEL_THUMB_H

#include <stddef.h>
#include <stdint.h>

namespace kernel {
namespace thumb {

// The longest side of a cache if the app asks for none: the same number as `epub.thumbnail` (docs/46, C11).
const int32_t kSide = 64;
// The ceiling, because a cache is a thumbnail and not a picture (the same as `book::kThumbMax`).
const int32_t kMaxSide = 256;

// **The face of a picture, written if it was not there**: `path` is the path of a door (`/sd/foto.jpg`) and `out` returns the cache's path
// —or that of the **file itself** when the picture is already so small that the cache would be the same drawing—. `false` and `why` when the file
// is not a picture this system reads, when the volume is not writable, when there is no room for the cache or when the name is
// too long for the path beside it. **A cache that is already there is not written**: what the measure says is whether the file does what
// the two words of its header say (docs/46, C11).
bool of_the_picture(const char* path, int32_t max, char* out, size_t out_cap, const char*& why);

// **A picture made in the glass's format, in the place the app says** (1.0.10, `fs.pack`): the map keeps the tiles of the OpenStreetMap as
// `ICS1` and throws the PNG away, and the one step it cannot do itself is this one —a decoder, a scaler and the packing of four
// bits—. It is the work of a face with a different rule: a face lives beside its picture and is never the picture itself, and this
// one goes exactly where it is told, **whatever size it already has**, because what is asked for is the packing and not a smaller
// drawing. `side` is the longest side of the packed picture, up to `kMaxSide`; `to` is the path it is written to, and the app's own
// ground is the one that decides whether it may (docs/40, docs/46, docs/70).
// **And with which tone** (1.0.12): `gamma` is the curve of `img::set_tone` —1,0 the grey as it is and larger darkens the
// middle tones— and what uses it is a drawing that needs it, like a pale-coloured map in sixteen levels; what does not say it
// stays with 1,0 and a book's face does not change (docs/30, docs/46).
bool pack_the_picture(const char* path, int32_t side, const char* to, float gamma, char* out, size_t out_cap,
                      const char*& why);

// **The cache that is there, without writing anything**: the file's path beside it if it is a whole `ICS1`, or `nullptr`. It is the question
// of whoever only wants to know whether the face is already there (docs/30, docs/46).
bool the_cache_beside(const char* path, char* out, size_t out_cap);

}  // namespace thumb
}  // namespace kernel

#endif  // LUNOK_KERNEL_THUMB_H
