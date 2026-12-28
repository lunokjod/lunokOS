package org.lunokos.emulator;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.location.OnNmeaMessageListener;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;

// The GNSS of the phone for the `android-device` model (docs/85): `start` subscribes to the sentences
// the phone's receiver says —the same NMEA 0183 that the MIA-M10Q of the T5S3 says— and every one of
// them crosses to the native side, which feeds it to the parser of the kernel. The fix, the satellites
// and the time of the sky therefore come out of the same code that reads the board's cable.
//
// It needs the location permission and the location switch of the phone: without either of them Android
// answers nothing, and `start` says so instead of pretending to listen.
public final class HostGps {
    private static native void nativeNmea(String sentence);

    private static HandlerThread thread;
    private static Handler handler;
    private static LocationManager manager;
    private static boolean listening;
    private static long fixes;

    private HostGps() {}

    public static boolean hasPermission() {
        final Context context = org.libsdl.app.SDLActivity.getContext();
        if (context == null) return false;
        // **`checkSelfPermission` is API 23** (28/12/2026): a phone with `minSdk` 21 asks the older door.
        if (android.os.Build.VERSION.SDK_INT < 23) {
            return context.checkPermission(Manifest.permission.ACCESS_FINE_LOCATION,
                    android.os.Process.myPid(), android.os.Process.myUid())
                    == PackageManager.PERMISSION_GRANTED;
        }
        return context.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)
                == PackageManager.PERMISSION_GRANTED;
    }

    public static boolean start() {
        final Context context = org.libsdl.app.SDLActivity.getContext();
        if (context == null || !hasPermission()) return false;
        if (android.os.Build.VERSION.SDK_INT < 24) return false;
        if (listening) return true;
        final LocationManager lm =
                (LocationManager) context.getSystemService(Context.LOCATION_SERVICE);
        if (lm == null || !lm.isProviderEnabled(LocationManager.GPS_PROVIDER)) return false;
        manager = lm;
        // **A thread of its own with a looper**: the callbacks of the system arrive on the looper of
        // whoever asked, and the thread of the kernel has none (docs/85).
        thread = new HandlerThread("lunok-gps");
        thread.start();
        handler = new Handler(thread.getLooper());
        handler.post(() -> {
            try {
                lm.requestLocationUpdates(LocationManager.GPS_PROVIDER, 1000L, 0.0f, locationListener,
                        Looper.myLooper());
                // **The `Handler` overload is API 30** (28/12/2026): on a phone before it the sentences arrive on
                // the looper of this thread, which is the one this lambda is running on (docs/85).
                if (android.os.Build.VERSION.SDK_INT >= 30) {
                    lm.addNmeaListener(nmeaListener, handler);
                } else {
                    lm.addNmeaListener(nmeaListener);
                }
            } catch (SecurityException | IllegalArgumentException e) {
                return;
            }
            listening = true;
        });
        return true;
    }

    public static void stop() {
        final LocationManager lm = manager;
        final Handler finish = handler;
        final HandlerThread gone = thread;
        manager = null;
        handler = null;
        thread = null;
        listening = false;
        if (lm == null || finish == null) return;
        finish.post(() -> {
            try {
                lm.removeUpdates(locationListener);
                lm.removeNmeaListener(nmeaListener);
            } catch (SecurityException e) {
                // Nothing to take away: the permission went with the app's lifetime.
            }
            if (gone != null) gone.quitSafely();
        });
    }

    // The sentences are all this band needs; the locations are asked for because Android only speaks
    // NMEA while somebody is listening to the position.
    private static final LocationListener locationListener = new LocationListener() {
        @Override
        public void onLocationChanged(Location location) {
            fixes++;
        }

        @Override
        public void onProviderEnabled(String provider) {}

        @Override
        public void onProviderDisabled(String provider) {}
    };

    // **`OnNmeaMessageListener` and not the old `NmeaListener`**: the first one exists since Android 7
    // (API 24) and the second was removed from the SDK in Android 12. A phone older than API 24 has a
    // GNSS this band cannot read the sentences of (docs/85).
    private static final OnNmeaMessageListener nmeaListener =
            new OnNmeaMessageListener() {
                @Override
                public void onNmeaMessage(String message, long timestamp) {
                    if (message != null && message.length() > 0) nativeNmea(message);
                }
            };
}
