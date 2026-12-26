// **The notifications of the phone for the board that is a phone** (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// A phone is not a board with a screen and a battery: it is a device whose notifications are the news of the day, and
// the `android-device` model is the only one that has them. The interface is a **stream and not a state**: what the
// board gives is a queue of records that were posted and removed, in the order they came, and whoever reads takes them
// out. A page that draws them is a page of the kernel, and the policy (how many are kept, what is drawn, whether a
// sound is made) is not here (docs/30, docs/50, docs/85).
#ifndef LUNOK_HAL_NOTIFICATIONS_H
#define LUNOK_HAL_NOTIFICATIONS_H

#include <stdint.h>

namespace hal {

// **One notification, as much as a page of this glass can say of it**: the app that posted it, its title and its text.
// The three are UTF-8 and cut to the size of the record, so a long message is a message the board cannot carry whole
// (docs/30, docs/50).
struct Notification {
  char app[32] = {0};
  char title[64] = {0};
  char text[192] = {0};
  // **When it was posted**, in the uptime clock of the board (ms since the boot), which is the one a page can subtract
  // from its own clock. `removed` says that the phone took it away and not that it arrived (docs/50).
  uint32_t at_ms = 0;
  bool removed = false;
};

// **What the board can do with them**: whether the phone has notifications at all, whether the person granted the app
// the access —without that Android answers nothing—, and how many have been posted and lost since the boot, which is
// what distinguishes «nobody has written to me» from «the access is not given» (docs/30, docs/50).
struct NotificationCaps {
  bool present = false;
  bool enabled = false;
  uint32_t posted = 0;
  uint32_t dropped = 0;
};

class INotifications {
 public:
  virtual ~INotifications() {}
  virtual NotificationCaps caps() const = 0;
  // **The oldest record that nobody has read**, taken out of the queue: false when there is none. It is a `next` and
  // not a `poll` because a notification is an event and not a reading — a page that asks twice does not see the same
  // one twice (docs/30, docs/50).
  virtual bool next(Notification& out) = 0;
  // **The queue thrown away**: what a page that has read them all does, or a person who says «forget them».
  virtual void forget() = 0;
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_NOTIFICATIONS_H
