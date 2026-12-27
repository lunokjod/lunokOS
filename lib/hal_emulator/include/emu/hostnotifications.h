// **The notifications of the phone this emulator runs on** (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// The Android band reads them from a `NotificationListenerService`, which is the only door Android opens to the
// notifications of the whole phone, and hands them over here. What the emulator keeps is **a queue of records** —the
// events that arrive— and **the shade**, which is what the phone has right now: the same shape the HAL asks for, so the
// kernel reads them with the code of a board and not with a code of the phone (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTNOTIFICATIONS_H
#define LUNOK_EMU_HOSTNOTIFICATIONS_H

#include <stdint.h>

#include "hal/notifications.h"

namespace emu {

// **What the phone does**: two answers, each one a call into Java —the list of what the shade holds now and the switch
// where the person grants the access—. A field that is null answers «this run has no phone» and the emulator falls back
// to the shade it keeps from what was posted (docs/85).
struct NotificationsBridge {
  int (*list)(hal::Notification* out, int cap);
  bool (*ask)();
};

void set_notifications_bridge(const NotificationsBridge& bridge);

// **One notification the phone has posted or removed**: the package and the name the phone calls it, its title and its
// text, and when the phone says it was posted —milliseconds since the epoch, or zero for now—. A text longer than the
// record is cut and not refused —a notification of ten lines is still a notification— (docs/85).
void post_notification(const char* app, const char* label, const char* title, const char* text, int64_t when_ms,
                       bool removed);

// **The whole record** (26/12/2026): the fields that the phone fills when a page asks for the shade, and the flags of
// the record are the bits of `hal::Notification`'s own (docs/50, docs/85).
void post_notification(const hal::Notification& one, bool removed);

// **Whether the person granted the app the access to the notifications**: Android answers nothing without it, and a
// page that says «no notifications» when the access is off would be a page that lies (docs/30, docs/85).
void set_notifications_enabled(bool on);
bool notifications_enabled();

// **Whether the switch of the system was opened from here**, which is what a case checks (docs/85).
bool notifications_asked();

// **The queue and the shade thrown away**: what a test does before its case.
void forget_notifications();

// The device of this run, or nullptr when the model is not a phone (docs/50).
hal::INotifications* emu_notifications();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTNOTIFICATIONS_H
