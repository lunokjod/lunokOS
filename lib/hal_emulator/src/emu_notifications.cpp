// The queue of notifications of the phone (26/12/2026): what the Android band hands over through
// `emu/hostnotifications.h` and what the kernel reads as a device of the board (docs/50, docs/85).
#include "emu/hostnotifications.h"

#include <string.h>

#include "emu/model.h"
#include "pal/pal.h"

namespace emu {
namespace {

// **Sixteen records**, which is more than a person reads on a page of this glass and few enough to be a queue and not a
// log: what arrives when the queue is full is lost and counted, because a page that says how many were read has to be
// able to say how many it never saw (docs/50).
const int kQueue = 16;

struct Slot {
  hal::Notification one;
  bool used;
};

Slot g_queue[kQueue];
int g_first = 0;
int g_count = 0;
uint32_t g_posted = 0;
uint32_t g_dropped = 0;
bool g_enabled = false;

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

class TheNotifications : public hal::INotifications {
 public:
  hal::NotificationCaps caps() const override {
    hal::NotificationCaps out;
    out.present = true;
    out.enabled = g_enabled;
    out.posted = g_posted;
    out.dropped = g_dropped;
    return out;
  }

  bool next(hal::Notification& out) override {
    if (g_count == 0) return false;
    out = g_queue[g_first].one;
    g_queue[g_first].used = false;
    g_first = (g_first + 1) % kQueue;
    --g_count;
    return true;
  }

  void forget() override {
    g_first = 0;
    g_count = 0;
    for (int i = 0; i < kQueue; ++i) g_queue[i].used = false;
  }

  const char* last_error() const override { return ""; }
};

}  // namespace

void post_notification(const char* app, const char* title, const char* text, bool removed) {
  ++g_posted;
  if (g_count >= kQueue) {
    ++g_dropped;
    return;
  }
  const int at = (g_first + g_count) % kQueue;
  hal::Notification& one = g_queue[at].one;
  copy_into(one.app, sizeof(one.app), app);
  copy_into(one.title, sizeof(one.title), title);
  copy_into(one.text, sizeof(one.text), text);
  one.at_ms = static_cast<uint32_t>(pal::system().millis());
  one.removed = removed;
  g_queue[at].used = true;
  ++g_count;
}

void set_notifications_enabled(bool on) { g_enabled = on; }

bool notifications_enabled() { return g_enabled; }

void forget_notifications() {
  g_first = 0;
  g_count = 0;
  g_posted = 0;
  g_dropped = 0;
  for (int i = 0; i < kQueue; ++i) g_queue[i].used = false;
}

hal::INotifications* emu_notifications() {
  // **Only the model that is a phone has this device**: the T5S3 and the Papers of this emulator are boards, and a
  // board that has no notifications says so with `nullptr` and not with an empty queue (docs/50, docs/85).
  if (!model_is("android-device")) return nullptr;
  static TheNotifications the_one;
  return &the_one;
}

}  // namespace emu
