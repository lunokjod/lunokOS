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

// **The flags of a notification**: the ones a person can be told about, which are the bits of Android's own flags and
// of its shade that mean something to a reader (docs/50).
const uint8_t kNotifOngoing = 1;        // FLAG_ONGOING_EVENT: it is a task in progress and cannot be swiped away
const uint8_t kNotifClearable = 2;      // StatusBarNotification.isClearable(): the person can swipe it away
const uint8_t kNotifSilent = 4;         // no sound and no vibration (a channel of low importance or none)
const uint8_t kNotifGroupSummary = 8;   // it holds the notifications of a conversation together (left out of the shade)
const uint8_t kNotifIndeterminate = 16; // a progress bar with no number
const uint8_t kNotifForeground = 32;    // FLAG_FOREGROUND_SERVICE: an app that keeps itself alive with it

// **One notification, as much as the board can carry of it** (26/12/2026, the owner: *«Amplia l'app de Notifications,
// vull tota l'informació que té la notificació»*): the app that posted it and how the phone calls that app, what it says
// —the short line, the whole body, the lines of an inbox, the subtext— and what the phone says about it —the channel,
// the category, the actions, the group, the badge, the progress, the colour, the importance and the flags—. They are
// UTF-8 and cut to the size of the record, so a message longer than its field is a message the board cannot carry whole
// (docs/30, docs/50).
struct Notification {
  char app[32] = {0};
  // **The name the phone gives that app** (`com.android.settings` is «Settings»), which is what a person reads, and
  // empty when the phone does not know it (docs/30, docs/50).
  char label[32] = {0};
  char title[64] = {0};
  // **The short line** the shade shows, which is what a notification of one line carries.
  char text[192] = {0};
  // **The whole body** (`EXTRA_BIG_TEXT`): a notification of several lines keeps the summary in `text` and the message
  // here, and this is the one a page that shows *all* of it reads.
  char big_text[384] = {0};
  // **The lines of an inbox** (`EXTRA_TEXT_LINES`, the messages of a conversation, the subjects of a mail), joined with
  // ` | ` because a record of this board is one string per field.
  char lines[224] = {0};
  // `EXTRA_SUB_TEXT`: the line of a notification that is part of a group (`2 new messages`).
  char subtext[48] = {0};
  // **The channel of the app** (the name Android gives it, `Battery`, or its id when it has no name): it is where a
  // person turns the notifications of an app on and off (docs/50).
  char channel[48] = {0};
  // `Notification.category`: `msg`, `call`, `alarm`, `progress`, `event`… and empty when the app names none.
  char category[24] = {0};
  // **The buttons of the notification** (`Reply`, `Mark as read`), joined with ` | `: what a person could do with it on
  // the phone.
  char actions[96] = {0};
  // **The group it belongs to** (`Notification.getGroup()`): two notifications of the same conversation carry the same.
  char group[40] = {0};
  // **When it was posted**, in milliseconds since the epoch, which is the moment the phone says and the one a page can
  // subtract from its own clock; zero when nobody has told the board what time it is. `removed` says that the phone
  // took it away and not that it arrived (docs/50).
  int64_t when_ms = 0;
  // **The badge** Android draws on the icon (`Notification.number`), zero when the app gives none.
  int32_t number = 0;
  // **The bar of a task in progress**: `progress` and `progress_max`, both -1 when there is none, and `kNotifIndeterminate`
  // in `flags` when the bar has no number to give.
  int32_t progress = -1;
  int32_t progress_max = -1;
  // **The colour the app asks for** (`Notification.color`, 0xRRGGBB), zero when it asks for none.
  int32_t color = 0;
  // **How important the phone says it is** (0 `none` … 5 `max`), -1 when the phone does not say.
  int8_t importance = -1;
  // The bits `kNotif*` above.
  uint8_t flags = 0;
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
  // **The notifications the phone has right now** (26/12/2026): a snapshot of the shade and not a stream, which is what
  // a page that lists them draws. `out` receives up to `cap` records, the newest first, and the answer is how many there
  // are —which may be more than `cap`, so the caller knows the list was cut— (docs/30, docs/50).
  virtual int list(Notification* out, int cap) = 0;
  // **The queue thrown away**: what a page that has read them all does, or a person who says «forget them».
  virtual void forget() = 0;
  // **The switch of the system** where the person grants the app the access to the notifications, which is a page of
  // Android and not something this board can decide by itself (docs/30, docs/85).
  virtual bool ask() = 0;
  virtual const char* last_error() const = 0;
};

}  // namespace hal

#endif  // LUNOK_HAL_NOTIFICATIONS_H
