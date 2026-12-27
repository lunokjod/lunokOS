// The file system as the interpreter sees it (docs/30), with the rules of
// docs/70: an app writes only inside its own ground, `/data/<id>/`, and inside its own
// settings, `/cfg/` —which is `cfg/<id>/` on the unit the person chose—, and every write
// is either the whole file or nothing.
//
// The kernel knows the VFS and the interpreter does not, so the reading
// operations and the writing ones are handed over at boot.
#include "kernel/meter.h"
#include "kernel/fs_ops.h"

#include <stdio.h>
#include <string.h>

#include "pal/pal.h"

#include "kernel/apps.h"
#include "kernel/cfg.h"
#include "kernel/log.h"
#include "kernel/thumb.h"
#include "kernel/vfs.h"
#include "luabind/luabind.h"

namespace kernel {
namespace {

const char kData[] = "/data";
const char kCfg[] = "/cfg";
const char kRes[] = "/res";
// **The one door of the apps** (0.88.20): the path `apps::root_of` answers for any app and the one through which an app
// reads its `res/` —the whole `/littlefs` is the disk of the system and does not belong to an app—. The door is the same
// for an app of the flash and an app of the card: the VFS knows which disk answered (docs/40, docs/70).
const char* const kApps = apps::kAppsDoor;
const char kFonts[] = "/fonts";
const char kSd[] = "/sd";
const char kRtc[] = "/rtc";
const char kFram[] = "/fram";

// The pool of open files. The number is the HAL's own pool size: a ninth file
// cannot open because there is no slot, and saying E_NO_HANDLES is better than
// whatever the backend would answer (docs/70).
const uint32_t kMaxOpenFiles = 8;

struct OpenFile {
  bool used;
  hal::IStorage* storage;
  hal::FileSlot slot;
  // Where the file is and how big it is. The backend does not say either without
  // being asked, and a seek needs both (docs/70).
  int64_t position;
  int64_t size;
};

OpenFile g_open[kMaxOpenFiles];
uint32_t g_open_count = 0;

// The id of the app that is running, or "" when this is not an app.
const char* ground_app() { return luabind::app_id(); }

// Is `path` `root` itself, or inside it?
bool under(const char* path, const char* root) {
  const size_t len = strlen(root);
  if (len == 0 || strncmp(path, root, len) != 0) return false;
  return path[len] == '\0' || path[len] == '/';
}

// A path the VFS understands: absolute, short enough to work with here, and with `/cfg`
// already turned into the app's own directory.
bool absolute(const char* in, char* out, size_t cap) {
  if (in == nullptr || in[0] == '\0') return false;
  char path[128];
  const int written = (in[0] == '/') ? snprintf(path, sizeof(path), "%s", in)
                                     : snprintf(path, sizeof(path), "/%s", in);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(path)) return false;

  // ".." is refused and not walked back: the VFS refuses it too, but here the answer can
  // say E_INVAL, which is what an app asking to climb out of its room should be told
  // (docs/70).
  if (strstr(path, "..") != nullptr) return false;

  // `/cfg` and `/res` are doors and not disks: the unit behind `/cfg` is the kernel's to
  // choose, and `/res` —an alias of the disk for a person— is the app's own `apps/<id>/res/`
  // once the interpreter asks. Each app sees only its own room behind either (docs/70).
  // `/cfg/x` from an app is `/cfg/<id>/x` and `/res/x` is `/apps/<id>/res/x` before the VFS
  // resolves; from the prompt they stay as written, because the shell is not an app.
  const char* app = ground_app();
  if (app[0] != '\0' && under(path, kCfg)) {
    const int placed = snprintf(out, cap, "%s/%s%s", kCfg, app, path + strlen(kCfg));
    return placed > 0 && static_cast<size_t>(placed) < cap;
  }
  if (app[0] != '\0' && under(path, kRes)) {
    // **An app's own files are wherever the app is** (0.86.0): the flash, or the card when it was installed there.
    // The root comes from the same place the run and the listing get it, so `res/` and the app can never disagree
    // (docs/40, docs/70).
    char root[96];
    if (!apps::root_of(app, root, sizeof(root))) snprintf(root, sizeof(root), "%s/%s", kApps, app);
    const int placed = snprintf(out, cap, "%s/res%s", root, path + strlen(kRes));
    return placed > 0 && static_cast<size_t>(placed) < cap;
  }
  snprintf(out, cap, "%s", path);
  return true;
}

// "/cfg/<id>" or "/cfg/<id>/..." — its own settings, on whichever unit answered.
// `absolute` has already put the id there, so this never sees a bare "/cfg".
bool inside_cfg(const char* path) {
  const char* app = ground_app();
  if (app[0] == '\0') return false;
  char prefix[64];
  const int written = snprintf(prefix, sizeof(prefix), "%s/%s", kCfg, app);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(prefix)) return false;
  const size_t len = static_cast<size_t>(written);
  if (strncmp(path, prefix, len) != 0) return false;
  return path[len] == '\0' || path[len] == '/';
}

// "/data/<id>" or "/data/<id>/..." — the only place an app may write.
bool inside_ground(const char* path) {
  const char* app = ground_app();
  if (app[0] == '\0') return false;
  char prefix[64];
  const int written = snprintf(prefix, sizeof(prefix), "%s/%s", kData, app);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(prefix)) return false;
  const size_t len = static_cast<size_t>(written);
  if (strncmp(path, prefix, len) != 0) return false;
  return path[len] == '\0' || path[len] == '/';
}

// The RTC memory and the FRAM are not drives of the system like `/littlefs` or `/nvs`: they are raw
// memory, with no layout and no keys, and **the app that writes decides the layout**. An app may
// read and write both, which is the whole reason those memories exist (docs/50, docs/70).
bool on_raw_memory(const char* path) { return under(path, kRtc) || under(path, kFram); }

// Where an app may go. The drives of the system are not its business: `/littlefs` is the
// disk a person writes to from the prompt and `/nvs` is the system's bookkeeping. An app
// has its places at the root and nowhere else (docs/70):
//
//   /data/<id>/   its own ground: read and write, and the disk is the limit
//   /cfg/         its own settings, on the unit the person chose: read and write
//   /rtc, /fram   raw memory: read and write, and the layout is the app's
//   /res/         its own static files (`apps/<id>/res/`): read, they are what it ships with
//   /apps/        the apps of any drive: read, a manifest is public
//   /fonts/       the faces the disk carries for everybody (`res/fonts/`): read, a face is shared
//   /sd/          the removable media: read, never write, a card is the person's
//
// Anything else —another app's ground, /littlefs/apps/..., /nvs/session— answers E_INVAL
// instead of being hidden: an app should know it asked for something that is not its.
// **The path a person named** (0.65.0). When the prompt starts an app with a path
// —`run edit /littlefs/notes.txt`— the app has the prompt's authority **over that path and no other**:
// it can read it and it can write it, which is what an editor needs to save where the person said. It is not
// a door to the disk: a path the app has not been given by the prompt keeps answering `E_INVAL`, and an app
// that opens a file from somewhere else cannot save it unless the prompt gave it (docs/30, docs/70).
bool on_the_named_path(const char* path) {
  const char* named = luabind::app_path();
  if (named == nullptr || named[0] == '\0') return false;
  char granted[128];
  if (!absolute(named, granted, sizeof(granted))) return false;
  // **The temporary of the named path is the named path too**: saving from an app means writing `<path>.tmp` and
  // renaming it, which is what the kernel does so that a write that dies halfway does not leave the file halfway
  // (docs/70). A temporary with another name does not go in.
  char temp[160];
  const int written = snprintf(temp, sizeof(temp), "%s.tmp", granted);
  if (written > 0 && static_cast<size_t>(written) < sizeof(temp) && strcmp(path, temp) == 0) return true;
  return under(path, granted);
}

// **L'AUTORITAT DEL PROMPT, PER A UNA APP D'ADMINISTRADOR** (0.190.257): an app whose manifest lists `admin` in its `permissions`
// walks the disk the way the prompt does —every mount, every folder— and writes wherever the mount is writable. It is the
// one door wider than a ground, and it is wider on purpose: the administrator's pack was a page that changes the system
// (the lock, the uninstall, the cache) and a page that changes the system needs to see the files it is changing. **The
// `/nvs` is not the disk**: it is the system's bookkeeping (the sessions, the settings as keys) and its row of the mount
// table is read-only, so this door reads it and cannot write it (docs/30, docs/70).
bool allowed_to_an_administrator(const char* path, bool writing, luabind::FsError& err) {
  if (!writing) return true;
  if (!vfs::is_writable(path)) {
    err = luabind::FsError::kInval;
    return false;
  }
  return true;
}

bool allowed(const char* path, bool writing, luabind::FsError& err) {
  if (luabind::app_is_admin()) return allowed_to_an_administrator(path, writing, err);
  if (!writing) {
    if (inside_ground(path) || inside_cfg(path) || on_raw_memory(path) || under(path, kApps) ||
        under(path, kFonts) || under(path, kSd) || on_the_named_path(path)) {
      return true;
    }
    err = luabind::FsError::kInval;
    return false;
  }
  if ((!inside_ground(path) && !inside_cfg(path) && !on_raw_memory(path) &&
       !on_the_named_path(path)) ||
      !vfs::is_writable(path)) {
    err = luabind::FsError::kInval;
    return false;
  }
  return true;
}

bool to_storage(const char* full, hal::IStorage*& storage, char* rel, size_t rel_cap) {
  return vfs::resolve(full, storage, rel, rel_cap);
}

// Creates every directory on the way to `rel`. It is what lets an app write in
// its own ground the first time, without telling it to make three directories
// first; one that is already there is not an error (docs/70).
void make_dirs(hal::IStorage* storage, char* rel) {
  for (char* p = rel + 1; *p != '\0'; ++p) {
    if (*p != '/') continue;
    *p = '\0';
    storage->mkdir(rel);
    *p = '/';
  }
}

int32_t read_at(const char* path, int64_t offset, char* buf, uint32_t len,
                luabind::FsError& err) {
  // A whole file read: open, read and close are one cost to the app and one row here (docs/70).
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return -1;
  }
  if (!allowed(full, false, err)) return -1;

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  // **One row for the whole read of a file**, open and close included: what an app pays is the read
  // (docs/30, docs/70).
  meter::Scope scope(meter::storage_id(meter::kOpRead, vfs::unit_of(storage)));
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kRead, slot)) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  if (offset > 0 && !storage->seek(slot, static_cast<uint32_t>(offset))) {
    storage->close(slot);
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  const int32_t got = storage->read(slot, buf, len);
  storage->close(slot);
  if (got < 0) {
    err = luabind::FsError::kIo;
    return -1;
  }
  return got;
}

int64_t size(const char* path, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return -1;
  }
  if (!allowed(full, false, err)) return -1;

  hal::Stat info;
  if (!vfs::stat(full, info) || info.type != hal::NodeType::kFile) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  return static_cast<int64_t>(info.size);
}

bool is_dir(const char* path, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, false, err)) return false;

  hal::Stat info;
  if (!vfs::stat(full, info)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  return info.type == hal::NodeType::kDir;
}

// **When the file was touched last** (0.199.0): the backend's own hour, and 0 when it does not keep one. The
// permission is the reading one (`allowed`), because an hour is something a file tells and not something written.
int64_t mtime(const char* path, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return 0;
  }
  if (!allowed(full, false, err)) return 0;

  hal::Stat info;
  if (!vfs::stat(full, info)) {
    err = luabind::FsError::kNoEnt;
    return 0;
  }
  return static_cast<int64_t>(info.mtime);
}

// The VFS lists through a sink of its own; this one only passes the entries on.
class VisitorSink : public hal::ListSink {
 public:
  explicit VisitorSink(luabind::DirVisitor& visitor) : visitor_(visitor) {}

  bool on_entry(const hal::ListEntry& entry) override {
    visitor_.visit(entry.name, static_cast<int>(entry.type), entry.size, entry.mtime);
    return true;
  }

 private:
  luabind::DirVisitor& visitor_;
};

bool list(const char* path, luabind::DirVisitor& visitor, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, false, err)) return false;

  VisitorSink sink(visitor);
  if (!vfs::list(full, sink)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  return true;
}

// Why a write failed, asked only when it failed: the room on the device is the
// expensive question (176 ms on this board, because it walks the whole file
// system), and a write that fits does not need to know it (docs/75).
// **What a disk that says no is saying** (0.190.24): a write that failed with room on the volume is the backend failing and
// not the backend not knowing how. It used to answer `E_UNSUPPORTED` —«the file system does not do that»—, which is a lie
// that sends a person to the wrong place: the card refused the open, and the card's own layer is the one that says why
// (docs/30, docs/70, docs/95).
luabind::FsError failure_code(const char* full, size_t len) {
  uint64_t total = 0;
  uint64_t free_bytes = 0;
  if (vfs::space(full, total, free_bytes) && free_bytes < len) {
    return luabind::FsError::kNoSpc;
  }
  return luabind::FsError::kIo;
}

// **Writing raw memory**: there are no files inside, the mount is the file, and what is written is what stays
// there. If what is to be written does not fit, nothing is written: half a memory changed is worse than a no,
// because what was in the other half cannot be recovered (docs/50, docs/70).
int64_t write_raw_memory(const char* full, const char* data, size_t len, int64_t started_ms,
                         luabind::FsError& err) {
  hal::IStorage* storage = nullptr;
  char rel[8];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  hal::Stat info;
  if (!storage->stat(rel, info) || info.type != hal::NodeType::kFile) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  if (len > info.size) {
    err = luabind::FsError::kNoSpc;
    return -1;
  }
  hal::FileSlot slot;
  if (!storage->open(rel, hal::OpenMode::kWrite, slot)) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  int32_t put = 0;
  if (len > 0) put = storage->write(slot, data, static_cast<uint32_t>(len));
  // The tail is zeroed: the memory keeps its size and what is read back is what was written and nothing of
  // what was there before.
  static const uint8_t kZeros[64] = {0};
  uint32_t left = static_cast<uint32_t>(info.size) - static_cast<uint32_t>(len);
  while (put >= 0 && left > 0) {
    const uint32_t chunk = (left < sizeof(kZeros)) ? left : static_cast<uint32_t>(sizeof(kZeros));
    const int32_t zeroed = storage->write(slot, kZeros, chunk);
    if (zeroed <= 0) break;
    left -= static_cast<uint32_t>(zeroed);
  }
  storage->close(slot);
  if (put < 0 || static_cast<size_t>(put) != len || left > 0) {
    err = failure_code(full, len);
    return -1;
  }
  const int64_t done_ms = pal::system().millis();
  log_printf(pal::kLogDebug, "FS", "raw write %u B in %lld ms", static_cast<unsigned>(len),
             static_cast<long long>(done_ms - started_ms));
  return static_cast<int64_t>(len);
}

// The file is written next to where it will be and renamed into place, so a
// write that dies halfway leaves the old file untouched (docs/70).
int64_t write_atomic(const char* path, const char* data, size_t len, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return -1;
  }
  if (!allowed(full, true, err)) return -1;

  // There is no quota: **the limit is the disk**, and when it says no the answer is the
  // disk's (`E_NOSPC`, asked only after the write failed and it has to explain itself).
  // The time of a write is kept because on this flash it is 60-80 ms and guessing where
  // it goes is not measuring (docs/75).
  const int64_t started_ms = pal::system().millis();

  // **Raw memory has no temporary and no rename** (0.65.1): `/rtc` and `/fram` are **one single file** each and their
  // name is the name of the mount, so there is no `/fram/x.tmp` to write to and then rename, and the middle path answered
  // `E_NOENT` —the `no such file or directory` an editor saw when saving there (found with `run hexedit /fram`, 4/11).
  // Here it is written in place: the bytes at the start of the memory and the rest at zero, because what has been written
  // is what has to be readable again, and a write that does not fit whole is `E_NOSPC` and not half a memory changed
  // (docs/50, docs/70).
  if (strcmp(full, kRtc) == 0 || strcmp(full, kFram) == 0) {
    return write_raw_memory(full, data, len, started_ms, err);
  }

  char temp[128];
  const int written = snprintf(temp, sizeof(temp), "%s.tmp", full);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(temp)) {
    err = luabind::FsError::kTooBig;
    return -1;
  }

  hal::IStorage* storage = nullptr;
  char temp_rel[128];
  if (!to_storage(temp, storage, temp_rel, sizeof(temp_rel))) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  make_dirs(storage, temp_rel);
  hal::FileSlot slot;
  if (!storage->open(temp_rel, hal::OpenMode::kWrite, slot)) {
    err = failure_code(full, len);
    return -1;
  }
  const int32_t put = storage->write(slot, data, static_cast<uint32_t>(len));
  storage->close(slot);
  if (put < 0 || static_cast<size_t>(put) != len) {
    storage->remove(temp_rel);
    err = failure_code(full, len);
    return -1;
  }

  hal::IStorage* target = nullptr;
  char target_rel[128];
  if (!to_storage(full, target, target_rel, sizeof(target_rel)) || target != storage) {
    storage->remove(temp_rel);
    err = luabind::FsError::kInval;
    return -1;
  }
  if (!storage->rename(temp_rel, target_rel)) {
    // **The rename on this disk does not replace** (0.190.25, the log of the wake for an alarm of 19/11). POSIX's `rename`
    // overwrites the destination; FatFs's `f_rename` answers `FR_EXIST` when the name is already taken —it registers a new
    // object in the folder and the folder says no—, so **the second write of a file that was already there failed
    // every time** and the first went well because there was no destination. It is the card's rule and not this system's, and it is why
    // the Clock's run file and the 2048's board never saved again after the first time (docs/70, docs/95).
    //
    // So the target is taken away and the rename tried once more. **The price is a window of one rename** —a current
    // that goes exactly there loses the old file and leaves the `.tmp` next to it— and the price of not doing it is a write
    // that never arrives. The first attempt is kept for the disks that do replace (the flash of this board, the host of the
    // emulator), so nothing pays the window that does not need it (docs/70).
    // **And since 0.190.154 this branch no longer opens with the card**: `SdCard::rename` makes the second attempt inside when
    // FatFs answers `EEXIST`, which is where it can be done without saying it twice. What is here stays as a net for a
    // disk that behaves like FatFs and does not know how to solve it (docs/70).
    // **And the destination is only touched if it is there**: a rename that fails for another reason —a card that has gone— must not take the
    // good file away on its way to failing again (docs/70).
    hal::Stat there;
    if (vfs::stat(full, there)) {
      log_printf(pal::kLogDebug, "FS", "%s: this disk does not rename over a file, so it is taken away first", target_rel);
      storage->remove(target_rel);
    }
    if (!storage->rename(temp_rel, target_rel)) {
      storage->remove(temp_rel);
      err = failure_code(full, len);
      return -1;
    }
  }
  const int64_t done_ms = pal::system().millis();
  log_printf(pal::kLogDebug, "FS", "write %u B in %lld ms", static_cast<unsigned>(len),
             static_cast<long long>(done_ms - started_ms));
  return static_cast<int64_t>(len);
}

bool mkdir(const char* path, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, true, err)) return false;

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  meter::Scope scope(meter::storage_id(meter::kOpWrite, vfs::unit_of(storage)));
  make_dirs(storage, rel);
  hal::Stat info;
  if (vfs::stat(full, info) && info.type == hal::NodeType::kDir) return true;  // already there
  if (!storage->mkdir(rel)) {
    err = luabind::FsError::kIo;
    return false;
  }
  return true;
}

bool remove(const char* path, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, true, err)) return false;

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  meter::Scope scope(meter::storage_id(meter::kOpWrite, vfs::unit_of(storage)));
  if (!storage->remove(rel)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  return true;
}

// **What a folder takes with it before saying so** (1.0.12, `fs.measure`): the walk of `rm -r` without the removal, which is
// the kernel's own (`vfs::measure`, the one the page of an app's data uses) and not a second recursion here. A folder that
// is not there is zeros and not a failure, because a page that asks what is inside a folder nobody wrote is asking a fair
// question (docs/30, docs/70).
bool measure_tree(const char* path, uint32_t& files, uint32_t& folders, uint64_t& bytes,
                  luabind::FsError& err) {
  err = luabind::FsError::kOk;
  files = 0;
  folders = 0;
  bytes = 0;
  char full[128];
  if (path == nullptr || !absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, false, err)) return false;

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  meter::Scope scope(meter::storage_id(meter::kOpList, vfs::unit_of(storage)));
  vfs::Dropped size;
  if (!vfs::measure(full, size)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  files = size.files;
  folders = size.folders;
  bytes = size.bytes;
  return true;
}

// **A folder and everything inside it, gone** (1.0.12, `fs.remove_all`): the same walk of `vfs::drop_tree` the prompt's
// `rm -r` and the uninstall use, so a folder goes the same way whichever door asked for it. **A file is not this call**:
// `fs.remove` takes it, and a call that answered "deleted" for a folder it did not touch would be a page that lies
// (docs/30, docs/70).
bool remove_tree(const char* path, uint32_t& files, uint32_t& folders, uint64_t& bytes,
                 luabind::FsError& err) {
  err = luabind::FsError::kOk;
  files = 0;
  folders = 0;
  bytes = 0;
  char full[128];
  if (path == nullptr || !absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(full, true, err)) return false;

  // **A mount is not a folder** (1.0.12): `/sd`, `/littlefs`, `/cfg` and `/apps` are rows of the table of mounts and
  // the root of a storage, so a walk that took one would take the whole card —or the flash of the system— under the name
  // of a folder, and the prompt's `rm -r` has never taken one either. What empties a volume is `fs.format`, which says so
  // and refuses a folder (docs/70).
  for (uint32_t i = 0, count = vfs::mount_count(); i < count; ++i) {
    if (strcmp(vfs::mount_path(i), full) == 0) {
      err = luabind::FsError::kInval;
      return false;
    }
  }

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  hal::Stat info;
  if (!vfs::stat(full, info)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  if (info.type != hal::NodeType::kDir) {
    err = luabind::FsError::kInval;
    return false;
  }
  meter::Scope scope(meter::storage_id(meter::kOpWrite, vfs::unit_of(storage)));
  vfs::Dropped gone;
  if (!vfs::drop_tree(full, gone)) {
    err = luabind::FsError::kIo;
    return false;
  }
  files = gone.files;
  folders = gone.folders;
  bytes = gone.bytes;
  return true;
}

bool rename_file(const char* from, const char* to, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  char from_full[128];
  char to_full[128];
  if (!absolute(from, from_full, sizeof(from_full)) ||
      !absolute(to, to_full, sizeof(to_full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  if (!allowed(from_full, true, err)) return false;
  if (!allowed(to_full, true, err)) return false;

  hal::IStorage* from_store = nullptr;
  hal::IStorage* to_store = nullptr;
  char from_rel[128];
  char to_rel[128];
  if (!to_storage(from_full, from_store, from_rel, sizeof(from_rel)) ||
      !to_storage(to_full, to_store, to_rel, sizeof(to_rel))) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  if (from_store != to_store) {
    err = luabind::FsError::kInval;  // a rename does not cross mounts
    return false;
  }
  meter::Scope scope(meter::storage_id(meter::kOpWrite, vfs::unit_of(from_store)));
  if (!from_store->rename(from_rel, to_rel)) {
    err = luabind::FsError::kNoEnt;
    return false;
  }
  return true;
}

// --- an open file ---------------------------------------------------------

int32_t find_free_slot() {
  for (uint32_t i = 0; i < kMaxOpenFiles; ++i) {
    if (!g_open[i].used) return static_cast<int32_t>(i) + 1;  // 0 means no handle
  }
  return -1;
}

OpenFile* file_at(int32_t handle) {
  if (handle <= 0 || static_cast<uint32_t>(handle) > kMaxOpenFiles) return nullptr;
  OpenFile& file = g_open[static_cast<uint32_t>(handle) - 1];
  return file.used ? &file : nullptr;
}

bool mode_from_name(const char* mode, hal::OpenMode& out) {
  if (mode == nullptr) return false;
  if (strcmp(mode, "r") == 0) {
    out = hal::OpenMode::kRead;
    return true;
  }
  if (strcmp(mode, "w") == 0) {
    out = hal::OpenMode::kWrite;
    return true;
  }
  if (strcmp(mode, "a") == 0) {
    out = hal::OpenMode::kAppend;
    return true;
  }
  if (strcmp(mode, "r+") == 0) {
    out = hal::OpenMode::kReadWrite;
    return true;
  }
  return false;
}

int32_t open_file(const char* path, const char* mode, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  hal::OpenMode how;
  if (!mode_from_name(mode, how)) {
    err = luabind::FsError::kInval;
    return -1;
  }

  // Reading needs nothing more than a place an app may read; the other modes write, so
  // only its own ground is allowed (docs/70).
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return -1;
  }
  const bool writing = (how != hal::OpenMode::kRead);
  if (!allowed(full, writing, err)) return -1;

  const int32_t handle = find_free_slot();
  if (handle < 0) {
    err = luabind::FsError::kNoHandles;
    return -1;
  }

  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(full, storage, rel, sizeof(rel))) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  if (writing) make_dirs(storage, rel);

  // A file that is not there is answered before the backend is asked to open it:
  // the ESP32 core logs an error for every open of a missing file, even a read
  // (measured on the board, 30/10). It also keeps the two failures apart: not
  // there (E_NOENT) and no handle left (E_NO_HANDLES) are not the same (docs/70).
  hal::Stat info;
  const bool exists = vfs::stat(full, info);
  if (!exists && !writing) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }

  OpenFile& file = g_open[static_cast<uint32_t>(handle) - 1];
  {
    // The open itself, against the unit it opens on (docs/30).
    meter::Scope scope(meter::storage_id(writing ? meter::kOpWrite : meter::kOpRead,
                                          vfs::unit_of(storage)));
    if (!storage->open(rel, how, file.slot)) {
      err = writing ? failure_code(full, 0) : luabind::FsError::kNoHandles;
      return -1;
    }
  }
  file.storage = storage;
  file.used = true;
  // The backend does not fill in the size of an open file, so it is taken from
  // the stat done above; a file opened for writing starts empty (docs/70).
  if (how == hal::OpenMode::kWrite) {
    file.size = 0;
  } else {
    file.size = (exists && info.type == hal::NodeType::kFile) ? static_cast<int64_t>(info.size) : 0;
  }
  file.position = (how == hal::OpenMode::kAppend) ? file.size : 0;
  ++g_open_count;
  return handle;
}

int32_t file_read(int32_t handle, char* buf, uint32_t len, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr) {
    err = luabind::FsError::kInval;
    return -1;
  }
  const int32_t got = [&]() {
    meter::Scope scope(meter::storage_id(meter::kOpRead, vfs::unit_of(file->storage)));
    return file->storage->read(file->slot, buf, len);
  }();
  if (got < 0) {
    err = luabind::FsError::kIo;
    return -1;
  }
  file->position += got;
  return got;
}

int64_t file_write(int32_t handle, const char* data, size_t len, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr) {
    err = luabind::FsError::kInval;
    return -1;
  }
  const int32_t put = [&]() {
    meter::Scope scope(meter::storage_id(meter::kOpWrite, vfs::unit_of(file->storage)));
    return file->storage->write(file->slot, data, static_cast<uint32_t>(len));
  }();
  if (put < 0 || static_cast<size_t>(put) != len) {
    err = luabind::FsError::kIo;
    return -1;
  }
  file->position += static_cast<int64_t>(len);
  if (file->position > file->size) file->size = file->position;
  return static_cast<int64_t>(len);
}

int64_t file_position(int32_t handle, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr) {
    err = luabind::FsError::kInval;
    return -1;
  }
  return file->position;
}

bool file_seek(int32_t handle, int64_t position, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr || position < 0) {
    err = luabind::FsError::kInval;
    return false;
  }
  bool moved = false;
  {
    meter::Scope scope(meter::storage_id(meter::kOpRead, vfs::unit_of(file->storage)));
    moved = file->storage->seek(file->slot, static_cast<uint32_t>(position));
  }
  if (!moved) {
    err = luabind::FsError::kInval;
    return false;
  }
  file->position = position;
  return true;
}

int64_t file_size(int32_t handle, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr) {
    err = luabind::FsError::kInval;
    return -1;
  }
  return file->size;
}

bool file_close(int32_t handle, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  OpenFile* file = file_at(handle);
  if (file == nullptr) {
    err = luabind::FsError::kInval;
    return false;
  }
  file->storage->close(file->slot);
  file->used = false;
  file->storage = nullptr;
  if (g_open_count > 0) --g_open_count;
  return true;
}

// **A module of the app that is running** (0.148.0, docs/46 D6): `require('shelf')` is `shelf.lua` in the folder the
// app was installed in —the flash, or the card when it was installed there, which is the same `root_of` the run and
// `/res` use, so the app and its files can never disagree— and nowhere else.
//
// **The name is checked here and not in the interpreter**, because this is where every other path is checked: no
// climbing (`..`), no unit and no dot, and `/` is a folder of the app, so `require('pages/chapter')` is
// `pages/chapter.lua`. A dot is refused because `require('a.b')` would be the name of a file with a dot in it in one
// reading of Lua and a folder in another, and one rule that is written is worth two that are guessed (docs/30).
// The path is built here once, for the size and for the read (1.2.11).
bool module_path(const char* name, char* full, size_t cap, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  if (name == nullptr || name[0] == '\0' || name[0] == '/' || full == nullptr || cap == 0) {
    err = luabind::FsError::kInval;
    return false;
  }

  const size_t name_len = strlen(name);
  if (name[name_len - 1] == '/' || strstr(name, "//") != nullptr) {
    err = luabind::FsError::kInval;
    return false;
  }
  for (size_t i = 0; i < name_len; ++i) {
    const char c = name[i];
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                       c == '-' || c == '/';
    if (!plain) {
      err = luabind::FsError::kInval;
      return false;
    }
  }

  const char* app = ground_app();
  if (app[0] == '\0') {
    err = luabind::FsError::kInval;
    return false;
  }
  char root[96];
  if (!apps::root_of(app, root, sizeof(root))) snprintf(root, sizeof(root), "%s/%s", kApps, app);

  const int written = snprintf(full, cap, "%s/%s.lua", root, name);
  if (written <= 0 || static_cast<size_t>(written) >= cap) {
    err = luabind::FsError::kTooBig;
    return false;
  }
  return true;
}

// **The size of a module**, asked before the read so that `require` takes the block of the text and not of the
// ceiling, as `read_source` does with the entry of an app (docs/75).
int32_t module_size(const char* name, luabind::FsError& err) {
  char full[192];
  if (!module_path(name, full, sizeof(full), err)) return -1;
  hal::Stat info;
  if (!vfs::stat(full, info) || info.type != hal::NodeType::kFile) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  if (info.size >= 0x7fffffffu) {
    err = luabind::FsError::kTooBig;
    return -1;
  }
  return static_cast<int32_t>(info.size);
}

int32_t module_source(const char* name, char* buf, uint32_t cap, luabind::FsError& err) {
  if (buf == nullptr || cap == 0) {
    err = luabind::FsError::kInval;
    return -1;
  }
  char full[192];
  if (!module_path(name, full, sizeof(full), err)) return -1;

  size_t len = 0;
  if (!vfs::read_file(full, buf, cap, len)) {
    err = luabind::FsError::kNoEnt;
    return -1;
  }
  // **A module that fills the block is refused**: the read stops at the ceiling of a module, and a text that reaches
  // it may be a text that was cut in half (docs/46, D6).
  if (len >= cap) {
    err = luabind::FsError::kTooBig;
    return -1;
  }
  return static_cast<int32_t>(len);
}

}  // namespace

// The mounts, filled straight from the VFS: /littlefs is mounted four times over
// the same partition, and saying so is the truth, not a duplicate (docs/70).
uint32_t mounts(luabind::MountInfo* out, uint32_t max) {
  const uint32_t count = vfs::mount_count();
  uint32_t used = 0;
  for (uint32_t i = 0; i < count && used < max; ++i) {
    const char* path = vfs::mount_path(i);
    const char* kind = vfs::mount_kind(i);
    const size_t path_len = strlen(path);
    const size_t kind_len = strlen(kind);
    if (path_len >= sizeof(out[used].path) || kind_len >= sizeof(out[used].kind)) continue;
    memcpy(out[used].path, path, path_len + 1);
    memcpy(out[used].kind, kind, kind_len + 1);
    out[used].writable = vfs::mount_writable(i);
    ++used;
  }
  return used;
}

// Room on a mount. It walks the file system, so nobody calls it behind an app's
// back: fs.space is the call that asks for it (docs/70).
bool space_at(const char* path, uint64_t& total, uint64_t& free_bytes, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  if (!vfs::space(path, total, free_bytes)) {
    err = luabind::FsError::kUnsupported;
    return false;
  }
  return true;
}

// **Emptying a volume** (0.171.0): the page of the eraser asks for a `/nvs` and for a `/sd`, and they are two different
// machines —the key-value store has no files, only keys— so this is where the two are told apart. The store is wiped one
// key at a time because that is the only write it has (`IKeyValue::erase`), and the names are collected **before** any of
// them goes: walking a store that is being erased is a walk that can skip what the erase moved (docs/70, docs/90).
const uint32_t kMaxNamespaces = 8;
const uint32_t kMaxKeys = 48;
const size_t kNameBytes = 24;

bool format_volume(const char* path, uint32_t& removed, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  removed = 0;
  char full[128];
  if (path == nullptr || !absolute(path, full, sizeof(full))) {
    err = luabind::FsError::kInval;
    return false;
  }
  // **A volume is the person's or an administrator's** (26/12/2026, the review the agent mode asked for): this is the one
  // door that reaches outside the ground of the app, and a page that is not an administrator gets `E_PERM` and nothing
  // erased. The prompt is not an app and goes on emptying any volume (docs/30, docs/70).
  if (ground_app()[0] != '\0' && !luabind::app_is_admin()) {
    err = luabind::FsError::kPerm;
    return false;
  }

  // **Only the root of a mount is a volume**: emptying `/sd/apps` is emptying one folder, which `fs.remove` is for, and a
  // call that took a folder for a volume would be a call that erases a card by accident (docs/30). **And only a mount that
  // is the whole storage** (0.171.1): `/data`, `/apps`, `/res` and `/fonts` are rows over the same flash, which means
  // that `IStorage::format` —which takes no path— would empty the entire disk under the name of one of its folders. A volume is
  // the row whose prefix inside the backend is empty, and a folder of a volume answers `E_INVAL` (docs/70).
  const char* kind = nullptr;
  const char* sub = nullptr;
  for (uint32_t i = 0, count = vfs::mount_count(); i < count; ++i) {
    if (strcmp(vfs::mount_path(i), full) == 0) {
      kind = vfs::mount_kind(i);
      sub = vfs::mount_sub(i);
      break;
    }
  }
  if (kind == nullptr || sub == nullptr || sub[0] != '\0') {
    err = luabind::FsError::kInval;
    return false;
  }

  // The key-value store: every key of every namespace, one erase at a time, with the names taken before the first one
  // goes —a walk of a store that is being erased can skip what the erase moved— (docs/70). **A namespace with more keys
  // than fit in one batch is walked again**: a wipe that stopped at the forty-eighth key would leave the rest and say it
  // was done.
  if (strcmp(kind, "nvs") == 0) {
    hal::IKeyValue* store = hal::platform().nvs();
    if (store == nullptr) {
      err = luabind::FsError::kUnavail;
      return false;
    }
    char spaces[kMaxNamespaces][kNameBytes] = {};
    uint32_t space_count = 0;
    const char* name = nullptr;
    bool first = true;
    while (space_count < kMaxNamespaces && store->next_namespace(name, first)) {
      snprintf(spaces[space_count], kNameBytes, "%s", name);
      ++space_count;
    }
    char keys[kMaxKeys][kNameBytes] = {};
    for (uint32_t s = 0; s < space_count; ++s) {
      for (;;) {
        uint32_t key_count = 0;
        name = nullptr;
        first = true;
        while (key_count < kMaxKeys && store->next(spaces[s], name, first)) {
          snprintf(keys[key_count], kNameBytes, "%s", name);
          ++key_count;
        }
        if (key_count == 0) break;
        uint32_t gone = 0;
        for (uint32_t k = 0; k < key_count; ++k) {
          if (store->erase(spaces[s], keys[k])) ++gone;
        }
        removed += gone;
        // A batch that let nothing go is a store that will not be walked again without an end.
        if (gone == 0 || key_count < kMaxKeys) break;
      }
    }
    return true;
  }

  // Any other volume: the backend empties it, and one that cannot says so instead of answering that there was nothing.
  hal::IStorage* storage = nullptr;
  char rel[8];
  if (!vfs::resolve(full, storage, rel, sizeof(rel)) || storage == nullptr) {
    err = luabind::FsError::kUnavail;
    return false;
  }
  if (!storage->format(removed)) {
    err = luabind::FsError::kUnsupported;
    return false;
  }
  return true;
}

// Where the settings go, as the kernel decided it at boot and as the person may have
// changed it since (docs/70). An app does not need any of these three: it writes /cfg and
// the rewrite in `absolute` does the rest.
const char* cfg_unit() { return cfg::unit(); }

bool cfg_set_unit(const char* unit, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  if (unit == nullptr) {
    err = luabind::FsError::kInval;
    return false;
  }
  // Refused, not ignored: a unit that is not mounted has no room for settings, and a
  // silent success would leave the person trusting a card that is not there.
  if (!cfg::set_unit(unit)) {
    err = luabind::FsError::kUnavail;
    return false;
  }
  return true;
}

int32_t cfg_dir(char* out, size_t cap, luabind::FsError& err) {
  err = luabind::FsError::kOk;
  if (!cfg::dir_for_app(out, cap, ground_app())) {
    err = luabind::FsError::kUnavail;
    return -1;
  }
  return static_cast<int32_t>(strlen(out));
}

bool app_path(const char* in, char* out, size_t cap) { return absolute(in, out, cap); }

bool write_allowed(const char* path, bool person, luabind::FsError& err) {
  // **The prompt is not an app**: a person writes on any drive that is mounted writable, and the rule of
  // an app's own ground would keep a page out of the card. An app gets exactly what `fs.write` gives it
  // (docs/30, docs/70).
  if (person) {
    if (!vfs::is_writable(path)) {
      err = luabind::FsError::kInval;
      return false;
    }
    return true;
  }
  return allowed(path, true, err);
}

bool write_path(const char* in, char* out, size_t cap, bool person, luabind::FsError& err) {
  if (!absolute(in, out, cap)) {
    err = luabind::FsError::kInval;
    return false;
  }
  return write_allowed(out, person, err);
}

bool app_make_way(const char* path) {
  hal::IStorage* storage = nullptr;
  char rel[128];
  if (!to_storage(path, storage, rel, sizeof(rel))) return false;
  make_dirs(storage, rel);
  return true;
}

// **`fs.thumbnail`: the thumbnail of a photo, and the system makes it** (0.192.38): the app must be able to **read** the file —the same
// question as `fs.read_at`— and the cache written next to it is the system's and not the app's, so it does not ask for the
// app's write permission: it is the same split as the cache of a book, which `book::thumbnail` writes because an app does not
// writes next to the book (docs/46 C6 and C11, docs/70).
bool thumbnail(const char* path, int32_t max, char* out, size_t cap, const char*& why) {
  why = nullptr;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    why = "that is not a path an app may name";
    return false;
  }
  luabind::FsError err = luabind::FsError::kOk;
  if (!allowed(full, false, err)) {
    why = "that is not a path an app may name";
    return false;
  }
  return kernel::thumb::of_the_picture(full, max, out, cap, why);
}

// **`fs.pack`: the photo turned into the glass format, where the app says** (1.0.10): the app must be able to **read** the photo —the same question as
// `fs.read_at`— and **write** where it wants, which is the rule of `fs.write`: its own ground and that is it. What does the work is the kernel
// (`thumb::pack_the_picture`), because decoding, scaling and packing four bits is not the business of a Lua file (docs/40, docs/70).
bool pack(const char* path, const char* to, int32_t side, float gamma, const char*& why) {
  why = nullptr;
  char full[128];
  if (!absolute(path, full, sizeof(full))) {
    why = "that is not a path an app may name";
    return false;
  }
  luabind::FsError err = luabind::FsError::kOk;
  if (!allowed(full, false, err)) {
    why = "that is not a picture an app may read";
    return false;
  }
  char dest[128];
  if (!absolute(to, dest, sizeof(dest)) || !allowed(dest, true, err)) {
    why = "an app writes only inside its own room";
    return false;
  }
  char out[128];
  return kernel::thumb::pack_the_picture(full, side, dest, gamma, out, sizeof(out), why);
}

void install_fs_ops() {
  luabind::FileOps ops;
  ops.read_at = &read_at;
  ops.size = &size;
  ops.is_dir = &is_dir;
  ops.mtime = &mtime;
  ops.list = &list;
  ops.write_atomic = &write_atomic;
  ops.mkdir = &mkdir;
  ops.remove = &remove;
  ops.measure = &measure_tree;
  ops.remove_all = &remove_tree;
  ops.rename = &rename_file;
  ops.format = &format_volume;
  ops.open = &open_file;
  ops.file_read = &file_read;
  ops.file_write = &file_write;
  ops.file_position = &file_position;
  ops.file_seek = &file_seek;
  ops.file_size = &file_size;
  ops.file_close = &file_close;
  ops.mounts = &mounts;
  ops.space = &space_at;
  ops.thumbnail = &thumbnail;
  ops.pack = &pack;
  ops.cfg_unit = &cfg_unit;
  ops.cfg_set_unit = &cfg_set_unit;
  ops.cfg_dir = &cfg_dir;
  ops.module_size = &module_size;
  ops.module_source = &module_source;
  luabind::set_file_ops(ops);
}

}  // namespace kernel
