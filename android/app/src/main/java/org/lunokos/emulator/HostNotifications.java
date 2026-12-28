package org.lunokos.emulator;

import android.app.Notification;
import android.content.ComponentName;
import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;
import android.text.TextUtils;

import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

// The notifications of the phone for the `android-device` model (26/12/2026, the owner: *«the app has to read every
// notification; I think it was a NotificationListenerService, implement it in the android board»*).
//
// `NotificationListenerService` is the only door Android opens to the notifications of the whole phone: the person
// grants the access once in the settings of the system and the system binds this service, which then hears every
// notification posted and removed. Each one crosses to the native side (`emu::post_notification`), which keeps the
// stream the kernel reads, and the shade —what the phone has right now— is asked with `getActiveNotifications()` when a
// page of this board lists them (docs/50, docs/85).
//
// Without the access the service is never bound and nothing arrives — `enabled(context)` says so, and the page of the app
// that reads them has to say it too instead of showing an empty list.
public final class HostNotifications extends NotificationListenerService {
    // **The pieces of one notification, the same `kFields` words in the same order as `android_notifications.cpp`**
    // (26/12/2026): the name of the app, its package, the title, the short text, the moment it was posted, the whole
    // body, the lines of an inbox, the subtext, the channel, the category, the actions, the group, the badge, the
    // progress, the most of the progress, the colour, the importance and the flags. A flat array and not a record with
    // separators, because a notification's text has tabs and newlines of its own (docs/85).
    private static final int kFields = 18;

    private static native void nativePosted(String[] fields, boolean removed);

    private static native void nativeEnabled(boolean on);

    // **The bound service**, which is the one that can answer what the shade holds: it is the system that makes one and
    // the one it is now. Null while the access is not granted or the system has not bound it yet (docs/85).
    private static volatile HostNotifications live;

    // **What the phone calls its apps**: the label of a package is a lookup of the `PackageManager` and the shade is read
    // again on every turn of a page, so the names already asked are kept; the listener of the system and the thread of
    // the kernel both touch it (28/12/2026), so the map is one of the concurrent ones (docs/85).
    private static final Map<String, String> labels = new ConcurrentHashMap<>();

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

    // **The same door, asked from the thread of the kernel**: it has no activity of its own and the context is SDL's,
    // which is the one this app is running in (docs/85).
    public static boolean openSettings() {
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null) return false;
        ask(ctx);
        return true;
    }

    // **The notifications the phone has right now**, newest first, `kFields` words each; or null when the service is not
    // bound, which is a different thing from «the phone has none». A group summary is left out: Android posts one to hold
    // the notifications of a conversation together and it is a container with no text of its own (docs/50, docs/85).
    public static String[] active() {
        final HostNotifications service = live;
        if (service == null) return null;
        StatusBarNotification[] found;
        try {
            found = service.getActiveNotifications();
        } catch (RuntimeException e) {
            return null;
        }
        if (found == null || found.length == 0) return new String[0];
        final List<StatusBarNotification> kept = new ArrayList<>();
        for (StatusBarNotification one : found) {
            if (one == null || one.getNotification() == null) continue;
            final Notification posted = one.getNotification();
            if ((posted.flags & Notification.FLAG_GROUP_SUMMARY) != 0) continue;
            kept.add(one);
        }
        // **The newest first**: a shade is read from the top. The order is not promised by the system.
        java.util.Collections.sort(kept, new java.util.Comparator<StatusBarNotification>() {
            @Override
            public int compare(StatusBarNotification a, StatusBarNotification b) {
                return Long.compare(b.getPostTime(), a.getPostTime());
            }
        });
        final String[] out = new String[kept.size() * kFields];
        for (int i = 0; i < kept.size(); ++i) {
            final String[] words = fieldsOf(kept.get(i));
            System.arraycopy(words, 0, out, i * kFields, kFields);
        }
        return out;
    }

    // **The pieces of a list of words joined by ` | `**, which is how the record of this board keeps the lines of an
    // inbox and the labels of the buttons: one string per field (docs/50, docs/85).
    private static String joined(CharSequence[] parts) {
        if (parts == null || parts.length == 0) return "";
        final StringBuilder out = new StringBuilder();
        for (CharSequence part : parts) {
            if (part == null) continue;
            final String one = part.toString().replace('\n', ' ').replace('\t', ' ').trim();
            if (one.isEmpty()) continue;
            if (out.length() > 0) out.append(" | ");
            out.append(one);
        }
        return out.toString();
    }

    private static String joinedActions(Notification.Action[] actions) {
        if (actions == null || actions.length == 0) return "";
        final StringBuilder out = new StringBuilder();
        for (Notification.Action action : actions) {
            if (action == null || action.title == null) continue;
            final String one = action.title.toString().trim();
            if (one.isEmpty()) continue;
            if (out.length() > 0) out.append(" | ");
            out.append(one);
        }
        return out.toString();
    }

    // **Everything the phone says about one notification**, in the `kFields` words both sides agree on: what it says
    // —title, short text, whole body, the lines of an inbox, the subtext— and what the phone says about it —the channel,
    // the category, the buttons, the group, the badge, the progress, the colour, the importance and the flags—.
    // **The flags are the bits of `hal::Notification`** —ongoing 1, clearable 2, silent 4, summary 8, indeterminate 16,
    // foreground 32— and not Android's own (docs/50).
    private static String[] fieldsOf(StatusBarNotification sbn) {
        final String[] out = new String[kFields];
        for (int i = 0; i < kFields; ++i) out[i] = "";
        final String app = (sbn.getPackageName() != null) ? sbn.getPackageName() : "";
        out[0] = labelOf(app);
        out[1] = app;
        // **When it was posted, in milliseconds since the epoch**, which is what the phone says and the same clock the
        // board has: the emulator on the phone takes its hour from the phone it runs in (docs/50, docs/85).
        out[4] = Long.toString(sbn.getPostTime());
        out[12] = "0";
        out[13] = "-1";
        out[14] = "-1";
        out[15] = "0";
        out[16] = "-1";
        out[17] = "0";
        final Notification posted = sbn.getNotification();
        if (posted == null) return out;

        String title = "";
        String text = "";
        String big = "";
        String sub = "";
        String lines = "";
        int progress = -1;
        int progressMax = -1;
        boolean indeterminate = false;
        if (posted.extras != null) {
            final Bundle extras = posted.extras;
            final CharSequence t = extras.getCharSequence(Notification.EXTRA_TITLE);
            if (t != null) title = t.toString();
            final CharSequence x = extras.getCharSequence(Notification.EXTRA_TEXT);
            if (x != null) text = x.toString();
            final CharSequence b = extras.getCharSequence(Notification.EXTRA_BIG_TEXT);
            if (b != null) big = b.toString();
            final CharSequence y = extras.getCharSequence(Notification.EXTRA_SUB_TEXT);
            if (y != null) sub = y.toString();
            lines = joined(extras.getCharSequenceArray(Notification.EXTRA_TEXT_LINES));
            // **The short line of a notification that gives none**: some apps put the summary there, some the lines of
            // the inbox and some only the whole body, and a row of the page that said nothing is a row that lies.
            if (text.isEmpty()) {
                final CharSequence w = extras.getCharSequence(Notification.EXTRA_SUMMARY_TEXT);
                if (w != null) text = w.toString();
                else if (!lines.isEmpty()) text = lines;
                else if (!big.isEmpty()) text = big;
            }
            progress = extras.getInt(Notification.EXTRA_PROGRESS, -1);
            progressMax = extras.getInt(Notification.EXTRA_PROGRESS_MAX, -1);
            indeterminate = extras.getBoolean(Notification.EXTRA_PROGRESS_INDETERMINATE, false);
        }

        // **The channel and its importance**, which is what a person turns on and off in the settings of Android: the
        // name of the channel when the phone has one and the id when it does not (docs/85).
        String channel = "";
        int importance = -1;
        if (android.os.Build.VERSION.SDK_INT >= 26) {
            final String id = posted.getChannelId();
            if (id != null && !id.isEmpty()) {
                channel = id;
                final Context ctx = org.libsdl.app.SDLActivity.getContext();
                if (ctx != null) {
                    try {
                        final android.app.NotificationManager nm =
                                (android.app.NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
                        final android.app.NotificationChannel found =
                                (nm != null) ? nm.getNotificationChannel(id) : null;
                        if (found != null) {
                            final CharSequence name = found.getName();
                            if (name != null && name.length() > 0) channel = name.toString();
                            importance = found.getImportance();
                        }
                    } catch (RuntimeException e) {
                        // The id is still the channel, and the row says it.
                    }
                }
            }
        }

        int flags = 0;
        if ((posted.flags & Notification.FLAG_ONGOING_EVENT) != 0) flags |= 1;
        if (sbn.isClearable()) flags |= 2;
        // **Silent**: a channel that makes no sound, or one that asks for neither a ring nor a buzz —the two fields of
        // the notification itself, which is what there is before Android 8 gave the sound to the channel—.
        final boolean quiet = (importance >= 0) ? (importance <= 2) : (posted.sound == null && posted.vibrate == null);
        if (quiet) flags |= 4;
        if ((posted.flags & Notification.FLAG_GROUP_SUMMARY) != 0) flags |= 8;
        if (indeterminate) flags |= 16;
        if ((posted.flags & Notification.FLAG_FOREGROUND_SERVICE) != 0) flags |= 32;

        out[2] = title;
        out[3] = text;
        out[5] = big;
        out[6] = lines;
        out[7] = sub;
        out[8] = channel;
        out[9] = (posted.category != null) ? posted.category : "";
        out[10] = joinedActions(posted.actions);
        out[11] = (posted.getGroup() != null) ? posted.getGroup() : "";
        out[12] = Integer.toString(posted.number);
        out[13] = Integer.toString(progress);
        out[14] = Integer.toString(progressMax);
        out[15] = Integer.toString(posted.color);
        out[16] = Integer.toString(importance);
        out[17] = Integer.toString(flags);
        return out;
    }

    // **The name the phone gives a package**, asked once: the package itself when Android does not know it.
    private static String labelOf(String app) {
        if (app == null || app.isEmpty()) return "";
        final String had = labels.get(app);
        if (had != null) return had;
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        // **Without a context there is no answer**, and the package is not one: a cache that keeps it would say
        // `org.telegram.messenger` for the rest of the run (seen on the phone, docs/85).
        if (ctx == null) return app;
        String words = app;
        try {
            final PackageManager pm = ctx.getPackageManager();
            final ApplicationInfo info = pm.getApplicationInfo(app, 0);
            final CharSequence label = pm.getApplicationLabel(info);
            if (label != null) words = label.toString();
        } catch (PackageManager.NameNotFoundException e) {
            words = app;
        } catch (RuntimeException e) {
            return app;
        }
        labels.put(app, words);
        return words;
    }

    // **And the app says it at its start**: the system binds the service when the access is granted, and a run that
    // starts with the permission already given has it before the service is up (docs/85).
    public static void markEnabled(boolean on) {
        nativeEnabled(on);
    }

    // **A listener that the system let go is asked to come back**: with the access granted and the app closed by Android
    // —or stopped from the settings— the service is not bound again on its own, and the shade is empty although the
    // permission is there (found on the phone: the access was granted and `dumpsys` had no live listener) (docs/85).
    public static void askToBind() {
        if (android.os.Build.VERSION.SDK_INT < 24) return;
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null || !enabled(ctx)) return;
        try {
            requestRebind(new ComponentName(ctx, HostNotifications.class));
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot ask for the listener: " + e);
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        nativeEnabled(enabled(this));
    }

    @Override
    public void onListenerConnected() {
        super.onListenerConnected();
        live = this;
        nativeEnabled(true);
    }

    @Override
    public void onListenerDisconnected() {
        super.onListenerDisconnected();
        live = null;
        nativeEnabled(false);
        // **A listener that the system let go is asked to come back**: the access is the person's and this app does not
        // lose it because a band of the phone was short of memory (docs/85).
        if (android.os.Build.VERSION.SDK_INT >= 24) {
            try {
                requestRebind(new ComponentName(this, HostNotifications.class));
            } catch (RuntimeException e) {
                android.util.Log.e("lunokOS", "cannot ask for the listener again: " + e);
            }
        }
    }

    @Override
    public void onDestroy() {
        if (live == this) live = null;
        super.onDestroy();
    }

    @Override
    public void onNotificationPosted(StatusBarNotification sbn) {
        send(sbn, false);
    }

    @Override
    public void onNotificationRemoved(StatusBarNotification sbn) {
        send(sbn, true);
    }

    // **What a page of this board can carry**: the same words the shade answers with, one record per notification.
    private void send(StatusBarNotification sbn, boolean removed) {
        if (sbn == null) return;
        nativePosted(fieldsOf(sbn), removed);
    }
}
