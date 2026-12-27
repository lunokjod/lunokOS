// **Saving what is in a canvas, done by the system** (0.192.51, the owner: *«If exporting the image to png is too heavy for the lua app,
// that the system does it (you hand it the canvas and it saves)»*).
//
// The app gives the canvas slot and the path, and does not give a single pixel: the ones in the canvas are already in the kernel, and passing them to Lua to
// bring them down again would be half a megabyte of travel for nothing (docs/30, docs/75). The format is an **eight-bit grey PNG** —the one
// any program opens and the one this house already knows how to read (`lib/img`)—, and the writer belongs to the image library: here there is
// only the path and the file (docs/30, docs/50).
#include "kernel/canvas_export.h"

#include "img/img.h"
#include "kernel/fs_ops.h"
#include "kernel/ui.h"
#include "kernel/vfs.h"
#include "hal/log.h"
#include "pal/pal.h"

namespace kernel {
namespace {

// **The writer's destination**: it writes where the VFS has said the path is, and a write that does not fit is a file left half
// do and what whoever asked for it has to know (docs/70).
class FileSink : public img::PngSink {
 public:
  FileSink(hal::IStorage* storage, hal::FileSlot& slot) : storage_(storage), slot_(slot) {}
  bool write(const uint8_t* data, uint32_t len) override {
    if (storage_ == nullptr) return false;
    return storage_->write(slot_, data, static_cast<int32_t>(len)) == static_cast<int32_t>(len);
  }

 private:
  hal::IStorage* storage_;
  hal::FileSlot& slot_;
};

}  // namespace

bool export_a_png(int16_t slot, const char* path, const char*& code, const char*& reason) {
  code = "E_IO";
  reason = "";
  if (path == nullptr || path[0] == '\0') {
    code = "E_INVAL";
    reason = "a file needs a path";
    return false;
  }
  // **The path is an app's and it goes through the door of the filesystem** (26/12/2026, found in the review the agent
  // mode asked for): the picture used to land wherever `vfs::resolve` found it —`/littlefs/...` included— because this
  // function took the path the page gave it. A page writes where it could write a file and nowhere else (docs/30, docs/70).
  char target[128];
  luabind::FsError err = luabind::FsError::kOk;
  if (!write_path(path, target, sizeof(target), false, err)) {
    code = "E_INVAL";
    reason = "an app writes only inside its own ground";
    return false;
  }
  uint16_t width = 0;
  uint16_t height = 0;
  uint32_t stride = 0;
  const uint8_t* pixels = ui::canvas_pixels(slot, width, height, stride);
  if (pixels == nullptr) {
    reason = "this canvas has no pixels of its own";
    return false;
  }
  // **The disk has to have room before writing to it**: a file that fills the card in the middle leaves the beginning of a picture there
  // and no way to tell it from a whole one, so what does not fit is said beforehand and nothing is touched (docs/70, docs/75).
  hal::IStorage* storage = nullptr;
  char rel[96];
  if (!vfs::resolve(target, storage, rel, sizeof(rel)) || storage == nullptr) {
    code = "E_INVAL";
    reason = "there is no ground at that path";
    return false;
  }
  const uint32_t bytes = img::png_bytes(width, height);
  if (bytes == 0) {
    code = "E_INVAL";
    reason = "this canvas has no size";
    return false;
  }
  uint64_t total = 0;
  uint64_t left = 0;
  if (storage->space(total, left) && left < bytes) {
    code = "E_NOSPC";
    reason = "there is not enough room on that ground for the picture";
    return false;
  }
  hal::FileSlot file;
  if (!storage->open(rel, hal::OpenMode::kWrite, file)) {
    reason = "the file would not open for writing";
    return false;
  }
  FileSink sink(storage, file);
  const int64_t began = pal::system().millis();
  const bool wrote = img::png_write(width, height, pixels, stride, sink);
  storage->close(file);
  if (!wrote) {
    reason = "the picture did not finish";
    // **Half a file is no file**: the row that did not go in leaves a PNG with no end, and a page that opened it would draw half a
    // drawing and believe the other half was paper (docs/46).
    storage->remove(rel);
    return false;
  }
  code = "";
  hal::logf(pal::kLogInfo, "EXPORT", "%s: %ux%u, %u B in %lld ms", path, static_cast<unsigned>(width),
            static_cast<unsigned>(height), static_cast<unsigned>(bytes),
            static_cast<long long>(pal::system().millis() - began));
  return true;
}

}  // namespace kernel
