// LittleFS backend for the ESP32.
//
// The partition is found by the label the board's table gives, which is why begin()
// gets the name explicitly. Handles come from a fixed pool: opening a file never
// allocates (docs/75).
// **The disk goes through the `esp_littlefs` component and through the POSIX calls** (0.190.90, and the only path since 0.190.176): the Arduino core
// had its own `LittleFS` object and this file kept the two doors —one per build— while both existed; the object was a thin thing over
// these same POSIX calls. What does not change is anything of the house: the VFS system, the name of the partition and the rule of never formatting the
// disc (docs/50, docs/70).
#include <dirent.h>
#include <esp_heap_caps.h>
#include <esp_littlefs.h>
#include <fcntl.h>
#include <esp_partition.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp32/storage.h"
#include "esp32/volume_wipe.h"
#include "hal/hal.h"
#include "hal/log.h"

namespace hal {
namespace {

const size_t kMaxFiles = 8;
const size_t kPathCap = 160;

// Where LittleFS is mounted in the system VFS. LittleFS.open() reads paths relative
// to it; POSIX calls (stat, mkdir, unlink, rename) need it in front.
const char kMountPoint[] = "/littlefs";

// **The same as `File` and only what this file asks of it** (0.190.90): a file descriptor and four system calls. With that the
// pool of eight files, the counter and the messages of full stay exactly as they were (docs/70, docs/75).
struct LunokFile {
  int fd = -1;

  explicit operator bool() const { return fd >= 0; }
  size_t size() const {
    struct stat info;
    return (fd >= 0 && fstat(fd, &info) == 0) ? static_cast<size_t>(info.st_size) : 0;
  }
  int32_t read(uint8_t* buf, size_t len) { return (fd >= 0) ? static_cast<int32_t>(::read(fd, buf, len)) : -1; }
  size_t write(const uint8_t* buf, size_t len) {
    return (fd >= 0) ? ::write(fd, buf, len) : 0;
  }
  bool seek(size_t pos, int) { return fd >= 0 && lseek(fd, static_cast<off_t>(pos), SEEK_SET) == static_cast<off_t>(pos); }
  void close() {
    if (fd >= 0) ::close(fd);
    fd = -1;
  }
};

LunokFile g_files[kMaxFiles];
// **The name of the partition, which in the ESP-IDF environment also asks for the free space** (0.190.90): the mount receives it as a parameter and it
// is left here, because `space` is a question to the same disk and must not guess it again (docs/70).
const char* g_partition_label = nullptr;
bool g_used[kMaxFiles] = {false};

// **A single name for a path** (0.190.92, the first flash with a disk): the VFS of the IDF wants the **whole** path
// (`/littlefs/res/fonts/…`) and this is the function that makes it out of what the house keeps (`res/fonts/…`). With the short name in the
// POSIX path, the disk mounted and every file said `errno 2`: `ls` worked because it uses `readdir` and the pages did not,
// because they open (docs/70).
void whole_path(const char* rel, char* out, size_t cap) {
  size_t used = 0;
  for (const char* p = kMountPoint; *p != '\0' && used + 1 < cap; ++p) out[used++] = *p;
  if (used + 1 < cap) out[used++] = '/';
  for (const char* p = rel; *p != '\0' && used + 1 < cap; ++p) out[used++] = *p;
  out[used] = '\0';
}

const char* mode_name(OpenMode mode) {
  switch (mode) {
    case OpenMode::kWrite:
      return "w";
    case OpenMode::kAppend:
      return "a";
    case OpenMode::kReadWrite:
      return "r+";
    case OpenMode::kRead:
      break;
  }
  return "r";
}

class Esp32Fs : public IStorage {
 public:
  bool stat(const char* rel, Stat& out) override {
    // The system VFS wants the whole path (/littlefs/apps/x), and the house keeps
    // paths relative to a mount (/apps/x): getting that wrong made every entry file
    // "not found" while the directories still listed (docs/70).
    char path[kPathCap];
    const int written = snprintf(path, sizeof(path), "%s/%s", kMountPoint, rel);
    if (written <= 0 || static_cast<size_t>(written) >= sizeof(path)) return false;
    // POSIX stat, and not the core's `exists()`: that one opened the file for reading
    // and the IDF logged "does not exist, no permits for creation" for a path that is
    // simply not there yet, which is the normal question here (docs/70).
    struct stat info;
    if (::stat(path, &info) != 0) return false;
    const bool dir = S_ISDIR(info.st_mode);
    out.type = dir ? NodeType::kDir : NodeType::kFile;
    out.size = dir ? 0 : static_cast<uint32_t>(info.st_size);
    // **The time of the flash is there** (0.199.0): littlefs saves the modification of every file —the component carries
    // `LITTLEFS_USE_MTIME` on— and the VFS gives it back as `st_mtime`, so an app can ask the age of a file it
    // has downloaded. Before it was set to zero here and to zero in the binding, and no app could know whether an answer was from yesterday (docs/30, docs/70).
    out.mtime = dir ? 0 : static_cast<int64_t>(info.st_mtime);
    return true;
  }

  bool list(const char* rel, ListSink& sink) override {
    char path[kPathCap];
    whole_path(rel, path, sizeof(path));
    // **The same walk with the system calls** (0.190.90): the VFS is the same and what changes is who reads it. The name
    // comes out whole from `readdir` and what the house wants is the last piece, and the type and the size are a `stat` of every child (docs/70).
    DIR* dir = opendir(path);
    if (dir == nullptr) return false;
    bool keep = true;
    for (struct dirent* one = readdir(dir); one != nullptr && keep; one = readdir(dir)) {
      if (strcmp(one->d_name, ".") == 0 || strcmp(one->d_name, "..") == 0) continue;
      ListEntry entry;
      entry.name = one->d_name;
      char full[kPathCap + 260];
      snprintf(full, sizeof(full), "%s%s%s", path, (path[strlen(path) - 1] == '/') ? "" : "/", one->d_name);
      struct stat info;
      const bool known = (::stat(full, &info) == 0);
      entry.type = (known && S_ISDIR(info.st_mode)) ? NodeType::kDir : NodeType::kFile;
      entry.size = (entry.type == NodeType::kDir || !known) ? 0 : static_cast<uint32_t>(info.st_size);
      entry.mtime = (known && entry.type == NodeType::kFile) ? static_cast<int64_t>(info.st_mtime) : 0;
      keep = sink.on_entry(entry);
    }
    closedir(dir);
    return true;
  }

  bool open(const char* rel, OpenMode mode, FileSlot& slot) override {
    int32_t free_index = -1;
    uint32_t in_use = 0;
    for (size_t i = 0; i < kMaxFiles; ++i) {
      if (g_used[i]) {
        ++in_use;
      } else if (free_index < 0) {
        free_index = static_cast<int32_t>(i);
      }
    }
    if (free_index < 0) {
      // **Eight files is the pool and the ninth is refused here** (docs/70): said
      // with the path, because an app that cannot open a file has no other way of
      // knowing that the reason was this pool and not the disk.
      logf(pal::kLogWarn, "FS", "no free handle for %s (%u of %u open)", rel,
           static_cast<unsigned>(in_use), static_cast<unsigned>(kMaxFiles));
      return false;
    }

    char path[kPathCap];
    whole_path(rel, path, sizeof(path));
    errno = 0;
    {
      const int flags = (mode == OpenMode::kRead)      ? O_RDONLY
                        : (mode == OpenMode::kWrite)   ? (O_WRONLY | O_CREAT | O_TRUNC)
                        : (mode == OpenMode::kAppend)  ? (O_WRONLY | O_CREAT | O_APPEND)
                                                       : O_RDWR;
      g_files[free_index].fd = ::open(path, flags, 0644);
    }
    if (!g_files[free_index]) {
      // **The core says `fopen(...) failed` and nothing else** (0.151.18), and the
      // three reasons behind it send a person to three different places: the file
      // is not there, the file system has no room, or the chip could not give the
      // `FILE`. **The heap here is the board's own RAM and not the sum with the
      // PSRAM** (0.151.19): the number that explained a whole afternoon of
      // `ENOMEM` was the first one, and `esp_get_free_heap_size()` counted the
      // extra memory in and said a megabyte and a half (docs/75).
      logf(pal::kLogWarn, "FS",
           "cannot open %s for %s: errno %d, %u of %u open, %u B of board RAM, %u B of psram", path,
           mode_name(mode), errno, static_cast<unsigned>(in_use), static_cast<unsigned>(kMaxFiles),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
      return false;
    }

    g_used[free_index] = true;
    slot.impl = &g_files[free_index];
    slot.size = static_cast<uint32_t>(g_files[free_index].size());
    return true;
  }

  int32_t read(FileSlot& slot, void* buf, uint32_t len) override {
    LunokFile* file = file_of(slot);
    if (file == nullptr) return -1;
    return static_cast<int32_t>(file->read(static_cast<uint8_t*>(buf), len));
  }

  int32_t write(FileSlot& slot, const void* buf, uint32_t len) override {
    LunokFile* file = file_of(slot);
    if (file == nullptr) return -1;
    return static_cast<int32_t>(file->write(static_cast<const uint8_t*>(buf), len));
  }

  bool seek(FileSlot& slot, uint32_t pos) override {
    LunokFile* file = file_of(slot);
    if (file == nullptr) return false;
    return file->seek(pos, SEEK_SET);
  }

  bool close(FileSlot& slot) override {
    LunokFile* file = file_of(slot);
    if (file == nullptr) return false;
    file->close();
    for (size_t i = 0; i < kMaxFiles; ++i) {
      if (&g_files[i] == file) g_used[i] = false;
    }
    slot.impl = nullptr;
    slot.size = 0;
    return true;
  }

  bool remove(const char* rel) override {
    char path[kPathCap];
    whole_path(rel, path, sizeof(path));
    return ::unlink(path) == 0;
  }

  bool mkdir(const char* rel) override {
    char path[kPathCap];
    whole_path(rel, path, sizeof(path));
    return ::mkdir(path, 0755) == 0 || errno == EEXIST;
  }

  bool rename(const char* from, const char* to) override {
    char from_path[kPathCap];
    char to_path[kPathCap];
    whole_path(from, from_path, sizeof(from_path));
    whole_path(to, to_path, sizeof(to_path));
    return ::rename(from_path, to_path) == 0;
  }

  // **Emptying the flash** (0.171.1): every file and every folder of the volume, counted, and **the superblock stays**. A
  // person asked for a page that formats the flash the way it formats a card, and the two are the same operation: the
  // filesystem is the one it was and what goes is what was in it (docs/50, docs/70). The boot keeps its rule and does not
  // format anything by itself.
  bool format(uint32_t& removed) override {
    char path[kPathCap];
    snprintf(path, sizeof(path), "%s/", kMountPoint);
    removed = 0;
    return volume::wipe(path, removed);
  }

  bool space(uint64_t& total, uint64_t& free) override {
    size_t bytes_total = 0;
    size_t bytes_used = 0;
    if (esp_littlefs_info(g_partition_label, &bytes_total, &bytes_used) != ESP_OK) return false;
    total = bytes_total;
    const uint64_t used = bytes_used;
    free = (total > used) ? (total - used) : 0;
    return true;
  }

  // **El flaix, rentat** (0.189.18): the filesystem writes the block of a file when the file is closed, and this system closes
  // every file inside the call that wrote it —`write_block` is the only writer of a session and it opens, writes and closes
  // in one go— so there is nothing held open here. **The ESP-IDF has no `sync()` that can be linked** (declared in
  // `unistd.h` and with no implementation, measured on 14/11): the honest answer is this one and not a call that does nothing; what
  // is left for the card is the rest of `power::settle_before_leaving` (docs/70, docs/75).
  bool flush() override { return true; }

 private:
  static LunokFile* file_of(FileSlot& slot) { return static_cast<LunokFile*>(slot.impl); }
};

Esp32Fs g_littlefs;

}  // namespace

IStorage* esp32_storage(const char* mount, const char* partition) {
  if (mount == nullptr || strcmp(mount, kMountPoint) != 0) return nullptr;
  if (partition == nullptr || partition[0] == '\0') return nullptr;

  static bool tried = false;
  static bool mounted = false;
  g_partition_label = partition;
  if (!tried) {
    tried = true;
    // The partition is found by its label, so the label has to match the one in the
    // board's table. Never rely on the core's default label.
    //
    // The disk is built by tools/make_disk.py and written by the uploader: this code
    // must never format it. The core's format-on-fail path writes a superblock with
    // name_max 255, which the same core then refuses to mount (it wants 32), so it
    // turns "no disk" into "a disk that never mounts" and throws away whatever the
    // uploader had left there. A board without a disk says so and waits for the image.
    // **`format_if_mount_failed` is false and has to be** (0.190.90): the rule of the house is that the firmware never formats the disk, and the
    // component has this door open; the disk is made by `tools/make_disk.py` (docs/50, docs/70).
    esp_vfs_littlefs_conf_t conf = {};
    conf.base_path = kMountPoint;
    conf.partition_label = partition;
    conf.format_if_mount_failed = 0;
    conf.read_only = 0;
    mounted = (esp_vfs_littlefs_register(&conf) == ESP_OK);
  }
  return mounted ? &g_littlefs : nullptr;
}

}  // namespace hal
