// **The notifications of the phone in the kernel** (26/12/2026, the owner: *«the app has to read every notification; I
// think it was a NotificationListenerService, implement it in the android board»*).
//
// The device belongs to the HAL and this module is the door Lua is given: a table `notif` with what the board says of
// its notifications and the two calls that read the queue —`next` takes the oldest and `forget` throws the rest away—.
// A board that is not a phone has no device, the ops stay empty and `notif` does not exist in the machine, which is
// what an app has to find before drawing a page of them (docs/30, docs/50, docs/85).
#include "kernel/notifications.h"

#include "kernel/meter.h"
#include "luabind/luabind.h"

namespace kernel {
namespace notifications {
namespace {

hal::INotifications* g_notifications = nullptr;

bool caps(hal::NotificationCaps& out) {
  if (g_notifications == nullptr) return false;
  out = g_notifications->caps();
  return true;
}

// **One record and not a list**: a page reads them one at a time and paints, and a list of every notification the phone
// posted while the app was closed would be a table nobody can hold on this heap (docs/30, docs/50).
bool next(hal::Notification& out) {
  if (g_notifications == nullptr) return false;
  // **The price of a record** (26/12/2026): on the phone this call crosses to Java, so it is counted like the sky's
  // reads and appears in the Cost tab (docs/30, docs/85).
  meter::Scope scope(meter::kNotifNext);
  return g_notifications->next(out);
}

// **The shade as it is now**: a snapshot and not a record out of a queue, which is the door a page that lists the
// notifications of the phone draws (docs/30, docs/50).
int list(hal::Notification* out, int cap) {
  if (g_notifications == nullptr) return 0;
  meter::Scope scope(meter::kNotifList);
  return g_notifications->list(out, cap);
}

// **The switch of the phone** where the person grants the access, which is the only thing a page that has no
// notifications can send them to (docs/30, docs/85).
bool ask() {
  if (g_notifications == nullptr) return false;
  return g_notifications->ask();
}

void forget() {
  if (g_notifications != nullptr) g_notifications->forget();
}

const char* last_error() { return (g_notifications != nullptr) ? g_notifications->last_error() : ""; }

}  // namespace

bool boot(hal::IPlatform& platform) {
  g_notifications = platform.notifications();
  luabind::NotificationsOps ops = {};
  if (g_notifications != nullptr) {
    ops.available = &available;
    ops.caps = &caps;
    ops.next = &next;
    ops.list = &list;
    ops.forget = &forget;
    ops.ask = &ask;
    ops.last_error = &last_error;
  }
  luabind::set_notifications_ops(ops);
  return g_notifications != nullptr;
}

bool available() { return g_notifications != nullptr; }

}  // namespace notifications
}  // namespace kernel
