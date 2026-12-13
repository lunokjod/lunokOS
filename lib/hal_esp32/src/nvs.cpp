// The key-value store of the ESP32, over the `nvs` partition.
//
// A namespace is an NVS namespace and a key is a key; the value is opaque bytes on
// both sides, like the emulator's one-file-per-key store. Nothing here knows what is
// being saved (docs/70).
#include <esp_idf_version.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <stdlib.h>
#include <string.h>

#include "hal/log.h"

#include "esp32/nvs.h"

namespace hal {
namespace {

// The data partition in the partition table.
const char kPartition[] = "nvs";

// A namespace and a key have to be plain names: they end up in the NVS index, and
// the point of refusing them here is that a typo is caught where it is made.
bool plain_name(const char* name) {
  if (name == nullptr || name[0] == '\0') return false;
  for (const char* p = name; *p != '\0'; ++p) {
    if (*p == '/' || *p == '\\' || *p == '.') return false;
  }
  return true;
}

// A copy that cannot be truncated silently: an NVS key is short by design, and one
// that does not fit is not a key of ours (docs/70).
bool copy_name(char* dst, size_t cap, const char* src) {
  size_t i = 0;
  for (; src[i] != '\0'; ++i) {
    if (i + 1 >= cap) return false;
    dst[i] = src[i];
  }
  dst[i] = '\0';
  return true;
}

// **The writes are held in memory until the board goes down** (0.190.109, the owner: *«Use the flush (force write) of the nvs only when
// the system switches off, I go to deepsleep or restart. Save the settings as long as possible without committing, because the nvs is in the
// flash and the flash has a very limited number of writes, counting that the nvs are blocks of 4k, to save a single byte... You have to try to make
// it last as much as possible»*). The store of the chip writes an entry to the flash at every `nvs_set_blob` and a whole page when the one it has
// fills up, so a counter that changes every minute is a page every few days; here what changes is noted **in the RAM** and what writes it
// is `commit()`, which the kernel already calls in `settle_before_leaving` —the way down, the shutdown and the restart— (docs/70, docs/75).
//
// A `get` reads what is pending and, if there is nothing, the store: what a person writes is read straight away (`cfg keyboard x` and right
// after `cfg keyboard`) and a pending `erase` is a key that is no longer there (docs/30, docs/70).
struct Pending {
  char ns[16];
  char key[16];
  uint8_t* bytes;  // nullptr means a key that has to be erased
  size_t len;
};

// **The store has to be switched on, and in an ESP-IDF build nobody does it** (0.190.117, the owner: *«[W][NVS] 1 of the 1 change(s) did not reach the
// flash: session/wake_at»*). `nvs_flash_init()` is what reads the partition, rebuilds it if it needs to and leaves `nvs_open` on; the Arduino
// kernel calls it at the start and that is why all this worked with `framework = arduino`. **In this build nobody called it**, so
// every `nvs_open` returned `ESP_ERR_NVS_NOT_INITIALIZED` and **nothing has ever been written to it**: the `0 setting(s)` of the start, the `cannot write the
// queue to nvs` of the first line you showed me and the `session/wake_at` of now are the same hole, seen three times (docs/50, docs/70).
//
// The error the IDF documents —a partition with no free pages or with a version that is not this build's— is solved **by erasing it**, which is what
// everybody does and what is said out loud here: the keys can be written again and what is there is a setting, not a datum (docs/70).
bool ensure_the_store() {
  static int8_t state = -1;  // -1 not tried, 0 no, 1 yes
  if (state >= 0) return state == 1;
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    logf(pal::kLogWarn, "NVS", "the store did not come up (%s); it is erased and made again", esp_err_to_name(err));
    if (nvs_flash_erase() != ESP_OK) {
      state = 0;
      return false;
    }
    err = nvs_flash_init();
  }
  state = (err == ESP_OK) ? 1 : 0;
  if (state == 0) logf(pal::kLogWarn, "NVS", "the store did not come up: %s", esp_err_to_name(err));
  return state == 1;
}

class Esp32Nvs : public IKeyValue {
 public:
  bool get(const char* ns, const char* key, void* buf, size_t cap, size_t& len) override {
    if (buf == nullptr || cap == 0 || !plain_name(ns) || !plain_name(key)) return false;
    if (!ensure_the_store()) return false;

    // **What has not been written yet rules** (0.190.109): a value that is waiting is the value, and a key waiting to be erased is a
    // key that is gone (docs/70).
    const int waiting = waiting_at(ns, key);
    if (waiting >= 0) {
      const Pending& row = pending_[waiting];
      if (row.bytes == nullptr || row.len > cap) return false;
      memcpy(buf, row.bytes, row.len);
      len = row.len;
      return true;
    }

    // The IDF's own open and not Arduino's `Preferences`: Preferences logs
    // `nvs_open failed: NOT_FOUND` when the namespace does not exist yet, and a board
    // that has never saved anything is not an error — it printed two of those lines
    // on every `provision` (measured on the board, 31/10).
    nvs_handle_t handle = 0;
    if (nvs_open(ns, NVS_READONLY, &handle) != ESP_OK) return false;
    // Only a blob is a value here: a key of another type belongs to the IDF or to
    // somebody else (the `phy` namespace keeps integers), and `nvs_get_blob` says
    // TYPE_MISMATCH and logs nothing (docs/70).
    size_t stored = 0;
    esp_err_t err = nvs_get_blob(handle, key, nullptr, &stored);
    if (err != ESP_OK || stored == 0 || stored > cap) {
      nvs_close(handle);
      return false;
    }
    err = nvs_get_blob(handle, key, buf, &stored);
    nvs_close(handle);
    if (err != ESP_OK) return false;
    len = stored;
    return true;
  }

  bool set(const char* ns, const char* key, const void* buf, size_t len) override {
    if (buf == nullptr || len == 0 || !plain_name(ns) || !plain_name(key)) return false;
    if (!ensure_the_store()) return false;
    // **I s'apunta, no s'escriu** (0.190.109): the bytes are copied out of the caller's buffer —it is a stack of the turn and it will be gone—
    // and they go to the flash at `commit`, which is the way down and not the turn (docs/70, docs/75).
    return remember(ns, key, static_cast<const uint8_t*>(buf), len);
  }

  bool set_now(const char* ns, const char* key, const void* buf, size_t len) {
    if (buf == nullptr || len == 0 || !plain_name(ns) || !plain_name(key)) return false;

    // **The path of the IDF and not the Arduino one** (0.190.90): `Preferences` is a wrapper of three calls of this same IDF and, on top of that,
    // writes a line when the namespace does not exist. Here the call is made directly, which is the same one the read of
    // above uses and the one that works for both environments —the Arduino one and the ESP-IDF one— (docs/50, docs/70).
    nvs_handle_t handle = 0;
    const esp_err_t opened = nvs_open(ns, NVS_READWRITE, &handle);
    if (opened != ESP_OK) {
      // **And why it does not open, said** (0.190.117): before, this door returned `false` and kept quiet, and a store that does not open and one that says no
      // eren el mateix silenci (docs/70, docs/95).
      logf(pal::kLogWarn, "NVS", "the space %s did not open (%s); %s/%s is not written", ns, esp_err_to_name(opened), ns, key);
      return false;
    }
    const esp_err_t put = nvs_set_blob(handle, key, buf, len);
    if (put == ESP_OK) (void)nvs_commit(handle);
    nvs_close(handle);
    // **And when the flash says no, it is said why** (0.190.109): until now this door returned `false` and the kernel could only say «cannot
    // write the queue»; the code of the IDF is what tells apart a full partition (`ESP_ERR_NVS_NOT_ENOUGH_SPACE`) from a value too big or
    // a namespace that does not open, and it is what a person needs to read (docs/70, docs/95).
    if (put != ESP_OK) {
      logf(pal::kLogWarn, "NVS", "the flash did not take %s/%s (%u B): %s", ns, key, static_cast<unsigned>(len),
           esp_err_to_name(put));
    }
    return put == ESP_OK;
  }

  bool erase(const char* ns, const char* key) override {
    if (!plain_name(ns) || !plain_name(key)) return false;
    if (!ensure_the_store()) return false;
    // **Erasing is noted too** (0.190.109): a key that is going does not have to cost a page to say so, and `commit` does it (docs/70).
    return remember(ns, key, nullptr, 0);
  }

  bool erase_now(const char* ns, const char* key) {
    if (!plain_name(ns) || !plain_name(key)) return false;

    // **And erasing what is not there is no error** (0.190.90): the same lesson as in `get`, without the Arduino wrapper in between.
    nvs_handle_t handle = 0;
    if (nvs_open(ns, NVS_READWRITE, &handle) != ESP_OK) return false;
    // **And the «it was not there» neither** (0.191.11, found in the owner's log): `nvs_erase_key` returns `ESP_ERR_NVS_NOT_FOUND` for a key
    // that does not exist, and this door counted it as a failure —so a way down that erased `session/detached` when it had never
    // been written said `1 of the 4 change(s) did not reach the flash` and a perfectly saved board was left with a warning (docs/70, docs/75).
    const esp_err_t gone = nvs_erase_key(handle, key);
    const bool removed = (gone == ESP_OK || gone == ESP_ERR_NVS_NOT_FOUND);
    if (gone == ESP_OK) (void)nvs_commit(handle);
    nvs_close(handle);
    return removed;
  }

  // Iteration goes through the IDF's own iterator: Arduino's Preferences has no way
  // to walk a namespace. In this IDF the iterator is the return value of
  // nvs_entry_find and nvs_entry_next, and it is released when it runs out.
  // **The key finder has two shapes and the system has two** (0.190.90): this IDF —4.4— starts the finder with
  // `nvs_entry_find(partition, space, type, &iterator)` and says the result in an `esp_err_t`, while the one the Arduino
  // kernel carries in 5 does the same and returns the iterator. Two lines here and the rest of the house knows nothing of this difference
  // (docs/50, docs/70).
  nvs_iterator_t find(const char* ns) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
    nvs_iterator_t it = nullptr;
    return (nvs_entry_find(kPartition, ns, NVS_TYPE_ANY, &it) == ESP_OK) ? it : nullptr;
#else
    return nvs_entry_find(kPartition, ns, NVS_TYPE_ANY);
#endif
  }

  nvs_iterator_t step(nvs_iterator_t it) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
    return (nvs_entry_next(&it) == ESP_OK) ? it : nullptr;
#else
    return nvs_entry_next(it);
#endif
  }

  bool next(const char* ns, const char*& key, bool& first) override {
    if (!plain_name(ns)) return false;
    if (!ensure_the_store()) return false;

    if (first) {
      release();
      first = false;
      iterator_ = find(ns);
    } else if (iterator_ != nullptr) {
      iterator_ = step(iterator_);
    }

    while (iterator_ != nullptr) {
      nvs_entry_info_t info;
      nvs_entry_info(iterator_, &info);  // void in this IDF
      if (copy_name(key_buf_, sizeof(key_buf_), info.key)) {
        key = key_buf_;
        return true;
      }
      iterator_ = step(iterator_);  // a key that does not fit is skipped
    }
    release();
    return false;
  }

  // The namespaces themselves: the same iterator, asked for with a null namespace
  // name, which hands back one entry per key. The names are remembered so a
  // namespace with three keys is listed once (docs/70).
  bool next_namespace(const char*& ns, bool& first) override {
    if (!ensure_the_store()) return false;
    if (first) {
      release();
      first = false;
      seen_count_ = 0;
      iterator_ = find(nullptr);
    } else if (iterator_ != nullptr) {
      iterator_ = step(iterator_);
    }

    while (iterator_ != nullptr) {
      nvs_entry_info_t info;
      nvs_entry_info(iterator_, &info);
      if (copy_name(key_buf_, sizeof(key_buf_), info.namespace_name) &&
          !already_seen(key_buf_)) {
        remember(key_buf_);
        ns = key_buf_;
        return true;
      }
      iterator_ = step(iterator_);
    }
    release();
    return false;
  }

  // **And the one that writes them all**, which is what the kernel calls when the board goes down (0.189.18, and now it is where the ones that were held end up:
  // 0.190.109). A pending row that the flash refuses is said and dropped: keeping it would be asking the same page again at the next
  // commit, and what has been lost is a setting and not the board (docs/70, docs/75).
  bool commit() override {
    if (pending_ == nullptr || pending_count_ == 0) return true;
    if (!ensure_the_store()) return false;
    // **What has been written, said with its keys** (0.190.111): the way down is the one moment the flash is touched, so it is the moment
    // to say how many keys have gone in and which ones —a list that at the end of the run is the only way to know whether a setting got there—.
    char names[kWaitingMost * 20 + 1] = {0};
    size_t used = 0;
    for (uint8_t i = 0; i < pending_count_; ++i) {
      const int wrote = snprintf(names + used, sizeof(names) - used, "%s%s/%s", (i == 0) ? "" : " ", pending_[i].ns,
                                 pending_[i].key);
      if (wrote <= 0 || static_cast<size_t>(wrote) >= sizeof(names) - used) break;
      used += static_cast<size_t>(wrote);
    }
    const uint8_t how_many = pending_count_;
    bool all = true;
    uint8_t did_not = 0;
    for (uint8_t i = 0; i < pending_count_;) {
      Pending& row = pending_[i];
      const bool taken = (row.bytes != nullptr) ? set_now(row.ns, row.key, row.bytes, row.len)
                                                : erase_now(row.ns, row.key);
      if (!taken) {
        all = false;
        ++did_not;
        ++refused_;
      }
      free(row.bytes);
      row.bytes = nullptr;
      row.len = 0;
      row.ns[0] = '\0';
      row.key[0] = '\0';
      ++i;
    }
    pending_count_ = 0;
    if (all) {
      logf(pal::kLogInfo, "NVS", "%u change(s) to the flash: %s", static_cast<unsigned>(how_many), names);
    } else {
      logf(pal::kLogWarn, "NVS", "%u of the %u change(s) did not reach the flash: %s", static_cast<unsigned>(did_not),
           static_cast<unsigned>(how_many), names);
    }
    return all;
  }

  // What the partition holds: used entries of total entries. A full store answers
  // ESP_ERR_NVS_NOT_ENOUGH_SPACE to the next save, and this is how a person sees it
  // coming (docs/70).
  bool stats(uint32_t& used, uint32_t& total) override {
    if (!ensure_the_store()) return false;
    nvs_stats_t info;
    memset(&info, 0, sizeof(info));
    if (nvs_get_stats(nullptr, &info) != ESP_OK) return false;  // nullptr: the default partition
    used = info.used_entries;
    total = info.total_entries;
    return true;
  }

 private:
  bool already_seen(const char* name) const {
    for (uint32_t i = 0; i < seen_count_; ++i) {
      if (strcmp(seen_[i], name) == 0) return true;
    }
    return false;
  }

  void remember(const char* name) {
    if (seen_count_ >= kSeenMax) return;
    copy_name(seen_[seen_count_], sizeof(seen_[0]), name);
    ++seen_count_;
  }

  // **A row per key that waits** (0.190.109): twelve is more than the system writes between two ways down —the settings of `cfg`, the
  // alarms and the network are three of them— and a full table loses nothing: what it does is write what it has and start again (docs/75).
  static const uint8_t kWaitingMost = 12;

  int waiting_at(const char* ns, const char* key) const {
    if (pending_ == nullptr) return -1;
    for (uint8_t i = 0; i < pending_count_; ++i) {
      if (strcmp(pending_[i].ns, ns) == 0 && strcmp(pending_[i].key, key) == 0) return static_cast<int>(i);
    }
    return -1;
  }

  bool remember(const char* ns, const char* key, const uint8_t* bytes, size_t len) {
    if (the_waiting_list() == nullptr) return false;
    uint8_t* copy = nullptr;
    if (bytes != nullptr) {
      copy = static_cast<uint8_t*>(malloc(len));
      if (copy == nullptr) return false;
      memcpy(copy, bytes, len);
    }
    const int waiting = waiting_at(ns, key);
    if (waiting >= 0) {
      Pending& row = pending_[waiting];
      free(row.bytes);
      row.bytes = copy;
      row.len = len;
      return true;
    }
    if (pending_count_ >= kWaitingMost) {
      // **The full table writes what it has and starts again**: losing the oldest setting to keep a new one would be the wrong trade, and
      // what is paid is a page of the flash once and not at every turn (docs/75).
      commit();
    }
    if (pending_count_ >= kWaitingMost) {
      free(copy);
      return false;
    }
    Pending& row = pending_[pending_count_++];
    copy_name(row.ns, sizeof(row.ns), ns);
    copy_name(row.key, sizeof(row.key), key);
    row.bytes = copy;
    row.len = len;
    return true;
  }

  // **The table of the ones that wait, on the heap and not in the BSS** (0.190.109): twelve rows are four hundred and eighty bytes, and the Paper —which plays with
  // the last hundreds of bytes of its DRAM— stopped linking for two hundred and eighty. So the table is asked for at the first
  // value that is noted and not before, and a board that writes nothing does not pay for it (docs/70, docs/75).
  Pending* pending_ = nullptr;
  uint8_t pending_count_ = 0;

  Pending* the_waiting_list() {
    if (pending_ == nullptr) {
      pending_ = static_cast<Pending*>(calloc(kWaitingMost, sizeof(Pending)));
    }
    return pending_;
  }
  // **How many times the flash has said no** (0.190.109): the number that says whether the disk of the keys is full, and which the log shows when
  // it happens instead of keeping quiet about it as until now (docs/70, docs/95).
  uint32_t refused_ = 0;

  static const uint32_t kSeenMax = 4;  // more than the system uses, by design
  char seen_[kSeenMax][16] = {{0}};
  uint32_t seen_count_ = 0;
  void release() {
    if (iterator_ != nullptr) {
      nvs_release_iterator(iterator_);
      iterator_ = nullptr;
    }
  }

  nvs_iterator_t iterator_ = nullptr;
  char key_buf_[32] = {0};
};

Esp32Nvs g_nvs;

}  // namespace

IKeyValue* esp32_nvs() { return &g_nvs; }

}  // namespace hal
