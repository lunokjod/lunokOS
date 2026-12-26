package org.lunokos.emulator;

import android.app.Notification;
import android.content.ComponentName;
import android.content.Context;
import android.os.Bundle;
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;
import android.text.TextUtils;

// The notifications of the phone for the `android-device` model (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// `NotificationListenerService` is the only door Android opens to the notifications of the whole phone: the person
// grants the access once in the settings of the system and the system binds this service, which then hears every
// notification posted and removed. Each one crosses to the native side (`emu::post_notification`), which keeps the
// queue the kernel reads (docs/50, docs/85).
//
// Without the access the service is never bound and nothing arrives — `enabled(context)` says so, and the page of the app
// that reads them has to say it too instead of showing an empty list.
public final class HostNotifications extends NotificationListenerService {
    private static native void nativePosted(String app, String title, String text);

    private static native void nativeRemoved(String app, String title, String text);

    private static native void nativeEnabled(boolean on);

    // **Whether the person granted the app the access**: the list of listeners of the system is a string of component
    // names separated by colons, and this app is one of them when its own name is in it. The context is asked to the
    // caller and not to SDL: this is read at the start of the activity, before SDL has one (docs/85).
    public static boolean enabled(Context context) {
        if (context == null) return false;
        final String flat = Settings.Secure.getString(context.getContentResolver(),
                "enabled_notification_listeners");
        if (TextUtils.isEmpty(flat)) return false;
        final ComponentName mine = new ComponentName(context, HostNotifications.class);
        for (String name : flat.split(":")) {
            final ComponentName other = ComponentName.unflattenFromString(name);
            if (other != null && other.equals(mine)) return true;
        }
        return false;
    }

    // **The door to the switch of the system**, so a page of this board can send the person to it without knowing
    // where Android keeps it.
    public static void ask(Context context) {
        if (context == null) return;
        try {
            final android.content.Intent intent =
                    new android.content.Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS);
            intent.addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot open the notification settings: " + e);
        }
    }

    // **And the app says it at its start**: the system binds the service when the access is granted, and a run that
    // starts with the permission already given has it before the service is up (docs/85).
    public static void markEnabled(boolean on) {
        nativeEnabled(on);
    }

    @Override
    public void onCreate() {
        super.onCreate();
        nativeEnabled(enabled(this));
    }

    @Override
    public void onListenerConnected() {
        super.onListenerConnected();
        nativeEnabled(true);
    }

    @Override
    public void onListenerDisconnected() {
        super.onListenerDisconnected();
        nativeEnabled(false);
    }

    @Override
    public void onNotificationPosted(StatusBarNotification sbn) {
        send(sbn, false);
    }

    @Override
    public void onNotificationRemoved(StatusBarNotification sbn) {
        send(sbn, true);
    }

    // **The three words a page of this glass can carry**: the app that posted it and its title and text. A
    // notification without a text is a notification with a title only, which is one of the two and not an error.
    private void send(StatusBarNotification sbn, boolean removed) {
        if (sbn == null) return;
        final String app = (sbn.getPackageName() != null) ? sbn.getPackageName() : "";
        String title = "";
        String text = "";
        final Notification posted = sbn.getNotification();
        if (posted != null && posted.extras != null) {
            final Bundle extras = posted.extras;
            final CharSequence t = extras.getCharSequence(Notification.EXTRA_TITLE);
            CharSequence x = extras.getCharSequence(Notification.EXTRA_TEXT);
            if (x == null) x = extras.getCharSequence(Notification.EXTRA_BIG_TEXT);
            if (x == null) x = extras.getCharSequence(Notification.EXTRA_SUMMARY_TEXT);
            title = (t != null) ? t.toString() : "";
            text = (x != null) ? x.toString() : "";
        }
        if (removed) {
            nativeRemoved(app, title, text);
        } else {
            nativePosted(app, title, text);
        }
    }
}
