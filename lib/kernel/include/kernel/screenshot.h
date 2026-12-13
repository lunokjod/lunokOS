// **The screen, saved as a picture** (0.192.59, the owner: *«A command to take a screenshot and choose the output format (for
// defecte ics) "screenshoot /sd/capture.ics"»*).
//
// **The pixels do not go through any block**: the glass has the image and this door reads it **one row at a time**
// (`hal::ISurface::read_row`) and writes it while reading it, so a capture of the whole page does not ask for the
// two hundred and sixty kilobytes a copy would take (docs/50, docs/75).
//
// **The extension says the format** and there are two, which are the two this system can write: **`ICS1`** —four bits per
// pixel, the cheapest file there is here and the one this house reads as any other picture— and **`PNG`** at eight bits of grey,
// which is what any program opens. A path with no extension is an `ICS1` and the extension is added; anything else is
// refused with the reason and is not guessed (docs/30, docs/46, docs/70).
#ifndef LUNOK_KERNEL_SCREENSHOT_H
#define LUNOK_KERNEL_SCREENSHOT_H

#include <stddef.h>

namespace kernel {
namespace screenshot {

// **A capture of the glass at `path`**. `written` returns the real path —with the extension that was added— so the line a
// person reads says the file that is there and not the one that was asked for. The two texts are the reason when it returns false —an `E_*` code and
// a sentence—, and a write that fails halfway **erases** what it left: a two-megabyte file half done is a picture
// that nobody can open and nobody knows is half done (docs/70, docs/75).
bool capture(const char* path, char* written, size_t cap, const char*& code, const char*& reason);

}  // namespace screenshot
}  // namespace kernel

#endif  // LUNOK_KERNEL_SCREENSHOT_H
