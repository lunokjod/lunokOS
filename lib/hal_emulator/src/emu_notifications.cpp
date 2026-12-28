// The notifications of the phone (26/12/2026): what the Android band hands over through
// `emu/hostnotifications.h` and what the kernel reads as a device of the board (docs/50, docs/85).
#include "emu/hostnotifications.h"

#include <string.h>

#include <mutex>

#include "emu/model.h"
#include "hal/hal.h"
#include "pal/pal.h"

namespace emu {
namespace {

// **Sixteen records in the stream**, which is more than a person reads on a page of this glass and few enough to be a
// queue and not a log: what arrives when the queue is full is lost and counted, because a page that says how many were
// read has to be able to say how many it never saw (docs/50).
const int kQueue = 16;
// **And the shade**: the notifications the phone has right now, which is what a page that lists them draws. It is a
// number of its own because a phone that has been quiet for an hour keeps what it was given and the stream is empty.
const int kShade = 24;

struct Slot {
  hal::Notification one;
  bool used;
};

Slot g_queue[kQueue];
int g_first = 0;
int g_count = 0;
Slot g_shade[kShade];
int g_shade_count = 0;
uint32_t g_posted = 0;
uint32_t g_dropped = 0;
bool g_enabled = false;
bool g_asked = false;
NotificationsBridge g_bridge = {};
// **The listener of the phone writes and the kernel reads** (28/12/2026): the queue and the shade are threads of two
// worlds, and a `Notification` is big enough to be read half updated (docs/50, docs/85).
std::mutex g_lock;

void copy_into(char* out, size_t cap, const char* text) {
  if (out == nullptr || cap == 0) return;
  if (text == nullptr) {
    out[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; text[i] != '\0' && i + 1 < cap; ++i) out[i] = text[i];
  out[i] = '\0';
}

// **The same notification posted twice is one notification**: Android updates a notification of the same app and the
// same title —the progress of a download, the last message of a conversation— and a shade that showed the two of them
// would be a shade that grows every time something moves (docs/50).
bool same_one(const hal::Notification& one, const char* app, const char* title) {
  return strcmp(one.app, (app != nullptr) ? app : "") == 0 && strcmp(one.title, (title != nullptr) ? title : "") == 0;
}

void remove_from_shade(const char* app, const char* title) {
  for (int i = 0; i < g_shade_count; ++i) {
    if (!same_one(g_shade[i].one, app, title)) continue;
    g_shade[i].used = false;
    for (int j = i; j + 1 < g_shade_count; ++j) g_shade[j] = g_shade[j + 1];
    --g_shade_count;
    g_shade[g_shade_count].used = false;
    return;
  }
}

void put_in_shade(const hal::Notification& one) {
  for (int i = 0; i < g_shade_count; ++i) {
    if (!same_one(g_shade[i].one, one.app, one.title)) continue;
    g_shade[i].one = one;
    return;
  }
  // **The oldest goes when the shade is full**: a notification that has been there the longest is the one a person has
  // already seen (docs/50).
  if (g_shade_count >= kShade) {
    for (int i = 1; i < g_shade_count; ++i) g_shade[i - 1] = g_shade[i];
    --g_shade_count;
  }
  g_shade[g_shade_count].one = one;
  g_shade[g_shade_count].used = true;
  ++g_shade_count;
}

int64_t the_epoch_ms() {
  hal::IClock* clock = hal::platform().clock();
  return (clock != nullptr) ? clock->epoch_ms() : 0;
}

class TheNotifications : public hal::INotifications {
 public:
  hal::NotificationCaps caps() const override {
    std::lock_guard<std::mutex> hold(g_lock);
    hal::NotificationCaps out;
    out.present = true;
    out.enabled = g_enabled;
    out.posted = g_posted;
    out.dropped = g_dropped;
    return out;
  }

  bool next(hal::Notification& out) override {
    std::lock_guard<std::mutex> hold(g_lock);
    if (g_count == 0) return false;
    out = g_queue[g_first].one;
    g_queue[g_first].used = false;
    g_first = (g_first + 1) % kQueue;
    --g_count;
    return true;
  }

  int list(hal::Notification* out, int cap) override {
    if (g_bridge.list != nullptr) return g_bridge.list(out, cap);
    std::lock_guard<std::mutex> hold(g_lock);
    // **The newest first**: a shade is read from the top, and the last one that arrived is the one a person looks for.
    int made = 0;
    for (int i = g_shade_count - 1; i >= 0; --i) {
      if (out != nullptr && made < cap) out[made] = g_shade[i].one;
      ++made;
    }
    return made;
  }

  void forget() override {
    std::lock_guard<std::mutex> hold(g_lock);
    g_first = 0;
    g_count = 0;
    for (int i = 0; i < kQueue; ++i) g_queue[i].used = false;
  }

  bool ask() override {
    g_asked = true;
    return (g_bridge.ask != nullptr) ? g_bridge.ask() : true;
  }

  const char* last_error() const override { return ""; }
};

}  // namespace

void set_notifications_bridge(const NotificationsBridge& bridge) { g_bridge = bridge; }

void post_notification(const char* app, const char* label, const char* title, const char* text, int64_t when_ms,
                       bool removed) {
  hal::Notification one;
  copy_into(one.app, sizeof(one.app), app);
  copy_into(one.label, sizeof(one.label), label);
  copy_into(one.title, sizeof(one.title), title);
  copy_into(one.text, sizeof(one.text), text);
  one.when_ms = when_ms;
  post_notification(one, removed);
}

void post_notification(const hal::Notification& one, bool removed) {
  std::lock_guard<std::mutex> hold(g_lock);
  ++g_posted;
  hal::Notification kept = one;
  kept.when_ms = (kept.when_ms > 0) ? kept.when_ms : the_epoch_ms();
  kept.removed = removed;
  // **The shade follows the phone**: one that arrives is there and one that the phone took away is gone (docs/50).
  if (removed) {
    remove_from_shade(kept.app, kept.title);
  } else {
    put_in_shade(kept);
  }
  if (g_count >= kQueue) {
    ++g_dropped;
    return;
  }
  const int at = (g_first + g_count) % kQueue;
  g_queue[at].one = kept;
  g_queue[at].used = true;
  ++g_count;
}

void set_notifications_enabled(bool on) {
  std::lock_guard<std::mutex> hold(g_lock);
  g_enabled = on;
}

bool notifications_enabled() {
  std::lock_guard<std::mutex> hold(g_lock);
  return g_enabled;
}

bool notifications_asked() {
  std::lock_guard<std::mutex> hold(g_lock);
  return g_asked;
}

void forget_notifications() {
  std::lock_guard<std::mutex> hold(g_lock);
  g_first = 0;
  g_count = 0;
  g_posted = 0;
  g_dropped = 0;
  g_shade_count = 0;
  g_asked = false;
  for (int i = 0; i < kQueue; ++i) g_queue[i].used = false;
  for (int i = 0; i < kShade; ++i) g_shade[i].used = false;
}

hal::INotifications* emu_notifications() {
  // **Only the model that is a phone has this device**: the T5S3 and the Papers of this emulator are boards, and a
  // board that has no notifications says so with `nullptr` and not with an empty queue (docs/50, docs/85).
  if (!model_is("android-device")) return nullptr;
  static TheNotifications the_one;
  return &the_one;
}

}  // namespace emu
