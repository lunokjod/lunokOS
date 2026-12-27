package org.lunokos.emulator;

import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.drawable.Drawable;
import android.provider.Settings;

import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

// The phone as a launcher for the `android-device` model (26/12/2026, the owner: *«add a HOME intent to the android board.
// To be able to act as a launcher, list apps, run them...»*).
//
// The app declares the HOME intent in the manifest and Android offers it as a home screen once the person chooses it;
// this class is the rest of a launcher: the apps the phone has (`PackageManager` answers the activities of a
// MAIN/LAUNCHER intent), the door to start one and the switch where the person picks the home (docs/50, docs/85).
//
// Every answer is a static method that the native side calls through JNI (`android_launcher.cpp`), the same way the
// GNSS of `HostGps` is called the other way round.
public final class HostLauncher {

    private HostLauncher() {}

    private static Context context() {
        return org.libsdl.app.SDLActivity.getContext();
    }

    // **The apps the phone would draw in a grid**: one entry per package that has an activity of a MAIN/LAUNCHER intent,
    // as `packageName<TAB>label`. The package is what `run` takes, and a package with two launcher entries is one app.
    public static String[] apps() {
        final Context ctx = context();
        if (ctx == null) return new String[0];
        final PackageManager pm = ctx.getPackageManager();
        final Intent intent = new Intent(Intent.ACTION_MAIN);
        intent.addCategory(Intent.CATEGORY_LAUNCHER);
        List<ResolveInfo> found;
        try {
            found = pm.queryIntentActivities(intent, 0);
        } catch (RuntimeException e) {
            return new String[0];
        }
        if (found == null || found.isEmpty()) return new String[0];
        final List<String> out = new ArrayList<>();
        final Set<String> seen = new HashSet<>();
        for (ResolveInfo one : found) {
            if (one == null || one.activityInfo == null) continue;
            final String id = one.activityInfo.packageName;
            if (id == null || id.isEmpty() || seen.contains(id)) continue;
            seen.add(id);
            CharSequence label = null;
            try {
                label = one.loadLabel(pm);
            } catch (RuntimeException e) {
                label = null;
            }
            final String words = (label != null) ? label.toString() : id;
            out.add(id + "\t" + words);
        }
        return out.toArray(new String[0]);
    }

    // **The picture of an app of the phone** (26/12/2026, the owner: *«Fes una app lua que llisti les apps android,
    // obtingui les seves icones i les mostri en una graella»*): the icon Android draws for its launcher entry, rasterised
    // at the size a cell of this glass holds —96 pixels, which is ten millimetres— and given as a PNG, the one format of
    // a picture the kernel of this system reads whole (docs/30, docs/85). What is drawn is the drawable of the entry and
    // not a bitmap of it: an adaptive icon of Android 8 and up is two layers and a mask, and the mask is applied here.
    private static final int kIconSide = 96;

    public static byte[] icon(String id) {
        final Context ctx = context();
        if (ctx == null || id == null || id.isEmpty()) return null;
        final PackageManager pm = ctx.getPackageManager();
        Drawable mark = null;
        try {
            final Intent intent = new Intent(Intent.ACTION_MAIN);
            intent.addCategory(Intent.CATEGORY_LAUNCHER);
            intent.setPackage(id);
            final List<ResolveInfo> found = pm.queryIntentActivities(intent, 0);
            if (found != null) {
                for (ResolveInfo one : found) {
                    if (one == null) continue;
                    mark = one.loadIcon(pm);
                    if (mark != null) break;
                }
            }
            if (mark == null) mark = pm.getApplicationIcon(id);
        } catch (PackageManager.NameNotFoundException e) {
            return null;
        } catch (RuntimeException e) {
            return null;
        }
        if (mark == null) return null;
        try {
            final Bitmap bmp = Bitmap.createBitmap(kIconSide, kIconSide, Bitmap.Config.ARGB_8888);
            final Canvas canvas = new Canvas(bmp);
            // **The shape of the icon is its own**: an icon that is not square is centred in the cell and not stretched.
            final int wide = mark.getIntrinsicWidth();
            final int high = mark.getIntrinsicHeight();
            int left = 0;
            int top = 0;
            int right = kIconSide;
            int bottom = kIconSide;
            if (wide > 0 && high > 0 && wide != high) {
                if (wide > high) {
                    final int tall = Math.max(1, kIconSide * high / wide);
                    top = (kIconSide - tall) / 2;
                    bottom = top + tall;
                } else {
                    final int broad = Math.max(1, kIconSide * wide / high);
                    left = (kIconSide - broad) / 2;
                    right = left + broad;
                }
            }
            mark.setBounds(left, top, right, bottom);
            mark.draw(canvas);
            final ByteArrayOutputStream out = new ByteArrayOutputStream();
            if (!bmp.compress(Bitmap.CompressFormat.PNG, 100, out)) return null;
            bmp.recycle();
            return out.toByteArray();
        } catch (RuntimeException e) {
            return null;
        } catch (OutOfMemoryError e) {
            return null;
        }
    }

    // **Starting an app of the phone by its package name**, with the intent its launcher entry asks for. The flag of a
    // new task is what a page of this board needs: the call comes from the thread of the kernel and not from an activity.
    public static boolean run(String id) {
        final Context ctx = context();
        if (ctx == null || id == null || id.isEmpty()) return false;
        final PackageManager pm = ctx.getPackageManager();
        Intent launch = null;
        try {
            launch = pm.getLaunchIntentForPackage(id);
        } catch (RuntimeException e) {
            launch = null;
        }
        if (launch == null) return false;
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            ctx.startActivity(launch);
        } catch (RuntimeException e) {
            return false;
        }
        return true;
    }

    // **Whether this app is already the home screen of the phone**: the person chooses it once and Android remembers it.
    public static boolean isHome() {
        final Context ctx = context();
        if (ctx == null) return false;
        final Intent home = new Intent(Intent.ACTION_MAIN);
        home.addCategory(Intent.CATEGORY_HOME);
        try {
            final ResolveInfo best = ctx.getPackageManager().resolveActivity(home, PackageManager.MATCH_DEFAULT_ONLY);
            if (best == null || best.activityInfo == null || best.activityInfo.packageName == null) return false;
            return ctx.getPackageName().equals(best.activityInfo.packageName);
        } catch (RuntimeException e) {
            return false;
        }
    }

    // **Back to the home screen of the phone**, whoever the home is.
    public static boolean home() {
        final Context ctx = context();
        if (ctx == null) return false;
        final Intent home = new Intent(Intent.ACTION_MAIN);
        home.addCategory(Intent.CATEGORY_HOME);
        home.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            ctx.startActivity(home);
        } catch (RuntimeException e) {
            return false;
        }
        return true;
    }

    // **The page of Android's settings where the home screen is chosen**: this board cannot make itself the home of the
    // phone, so it takes the person there.
    public static boolean askHome() {
        final Context ctx = context();
        if (ctx == null) return false;
        try {
            final Intent intent = new Intent(Settings.ACTION_HOME_SETTINGS);
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            ctx.startActivity(intent);
        } catch (RuntimeException e) {
            return false;
        }
        return true;
    }
}
