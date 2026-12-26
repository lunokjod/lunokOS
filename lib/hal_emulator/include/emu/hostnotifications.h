// **The notifications of the phone this emulator runs on** (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// The Android band reads them from a `NotificationListenerService`, which is the only door Android opens to the
// notifications of the whole phone, and hands them over here. What the emulator keeps is **a queue of records**, the
// same shape the HAL asks for, so the kernel reads them with the code of a board and not with a code of the phone
// (docs/50, docs/85).
#ifndef LUNOK_EMU_HOSTNOTIFICATIONS_H
#define LUNOK_EMU_HOSTNOTIFICATIONS_H

#include <stdint.h>

#include "hal/notifications.h"

namespace emu {

// **One notification the phone has posted or removed**: the three words a page of this glass can carry, and whether
// the phone took it away. A text longer than the record is cut and not refused —a notification of ten lines is still
// a notification— (docs/85).
void post_notification(const char* app, const char* title, const char* text, bool removed);

// **Whether the person granted the app the access to the notifications**: Android answers nothing without it, and a
// page that says «no notifications» when the access is off would be a page that lies (docs/30, docs/85).
void set_notifications_enabled(bool on);
bool notifications_enabled();

// **The queue thrown away**: what a test does before its case and what an app does when it has read them.
void forget_notifications();

// The device of this run, or nullptr when the model is not a phone (docs/50).
hal::INotifications* emu_notifications();

}  // namespace emu

#endif  // LUNOK_EMU_HOSTNOTIFICATIONS_H
