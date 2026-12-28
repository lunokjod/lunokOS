package org.lunokos.emulator;

import android.Manifest;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Bundle;
import android.system.Os;
import android.util.DisplayMetrics;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.io.Writer;

import org.libsdl.app.SDLActivity;

// The Java face of the emulator on Android (docs/85): SDLActivity starts `SDL_main` of
// `libmain.so` on its own thread once the surface is ready. Before that, the disk and the card
// travel in the APK as assets —read-only, with no links— and are copied here the first time;
// their paths are the emulator's own options. The card lives in `Android/media/<package>/sd`,
// which the file manager of the phone and the PC over MTP can see and fill without any permission.
// The board is the fictitious `android-device`, and the battery of its cell is the battery of the
// phone, read by `BatteryManager` and handed to the emulator through `nativeBattery`.
public class MainActivity extends SDLActivity {
    private static final String BOARD = "android-device";
    private static final int REQUEST_PERMISSIONS = 1;
    // The pixels per millimetre of the system's page (docs/93): 540 x 960 px is the 4.7 inches of
    // the e-ink glass. A board's page is measured with this ruler and the phone gives its own
    // millimetres, so an app drawn for the sheet keeps its physical size on the screen.
    private static final float PX_PER_MM = 9.2f;

    static {
        System.loadLibrary("main");
    }

    private File disk;
    private File state;
    private File card;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // **The console of the kernel to logcat** (27/12/2026): a phone keeps no `stdout` of an app, so what the system
        // prints —the boot, the `console.print` of a page, the errors of the interpreter— goes nowhere unless it is
        // given somewhere; from here `adb logcat -s lunokOS` has all of it (docs/86).
        nativeLogInit();
        prepare();
        // **`/tmp` does not exist on a phone**: the emulator writes the page it is fetching into a
        // temporary file and reads `TMPDIR` for the place, so the cache of the app is given to it
        // before the first request (docs/85).
        try {
            Os.setenv("TMPDIR", getCacheDir().getAbsolutePath(), false);
        } catch (Exception e) {
            Log.e("lunokOS", "cannot set TMPDIR: " + e);
        }
        // The class and the JVM of the HTTP client and of the GPS, taken here: the thread of the kernel
        // is not a thread of Java and a class it looked up itself is not this app's (docs/85).
        nativeHttpInit();
        nativeGpsInit();
        // **The launcher of the phone**: the class and the methods the kernel calls to list the apps of the phone,
        // start one and ask for the home screen —a thread of the kernel has no JVM of its own (docs/85).
        nativeLauncherInit();
        // **And the notifications**: the class and the two methods the kernel calls to read the shade and to open the
        // switch of the system, in the same breath and for the same reason (docs/85).
        nativeNotificationsInit();
        // **And the accessibility service of the phone**: the class and the four methods the kernel calls for a picture
        // of the screen and to open the switch where the person turns it on (docs/85).
        nativeAccessibilityInit();
        // **And the clipboard of the phone** (26/12/2026): the words a person copied there, which a long press on a box of
        // text of the board pastes at the caret (docs/85).
        nativeClipboardInit();
        // **And the microphone of the phone** (27/12/2026): the sound a person speaks, which the key of the Chat records
        // and posts to the speech service (docs/85, docs/86).
        nativeMicInit();
        super.onCreate(savedInstanceState);
        // **The GNSS of the phone needs the location permission and the microphone needs `RECORD_AUDIO`**
        // (27/12/2026): Android asks the person once and without the answer neither the position nor the recorder is
        // given (docs/85, docs/86). **The two are asked in one call and after SDL has a context** (28/12/2026):
        // `getContext()` is `null` before `super.onCreate`, and Android refuses a second `requestPermissions` of the
        // same start, so the microphone question was being dropped every time.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            final java.util.List<String> ask = new java.util.ArrayList<>();
            if (!HostGps.hasPermission()) ask.add(Manifest.permission.ACCESS_FINE_LOCATION);
            if (!HostAudio.allowed()) ask.add(Manifest.permission.RECORD_AUDIO);
            if (!ask.isEmpty()) {
                requestPermissions(ask.toArray(new String[0]), REQUEST_PERMISSIONS);
            }
        }
        // **Whether the person gave this app the notifications of the phone** (26/12/2026): the listener service says
        // it when the system binds it and this says it at the start, so a page that reads them knows whether an
        // empty queue is «nobody has written» or «the access is not given». It goes after SDL has a context of its
        // own, or the answer is a no that is not the person's (docs/85).
        HostNotifications.markEnabled(HostNotifications.enabled(this));
        // **And the listener is asked to come back** if the system has let it go while the app was stopped: without it
        // the access is granted and the shade is still empty (docs/85).
        HostNotifications.askToBind();
        registerReceiver(battery, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
    }

    @Override
    protected void onDestroy() {
        unregisterReceiver(battery);
        super.onDestroy();
    }

    private native void nativeBattery(int percent, boolean charging, boolean full, boolean onCable,
                                      int mv, int ma, int tempC10, int plugged);

    private native void nativeBack();

    private native void nativeLogInit();

    private native void nativeHttpInit();

    private native void nativeLauncherInit();

    private native void nativeNotificationsInit();

    private native void nativeAccessibilityInit();
    private native void nativeClipboardInit();

    private native void nativeMicInit();

    private native void nativeGpsInit();

    // **The back of the system is the key under the glass** (docs/85): the gesture of Android does not
    // close the app, it goes back one page of the app and leaves it —the launcher, which is not left—
    // exactly as the circle of the board does. The system's own answer (closing the activity) is what
    // the emulator must not do, because the board would go away with the phone's gesture.
    @Override
    public void onBackPressed() {
        nativeBack();
    }

    private final BroadcastReceiver battery = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (!Intent.ACTION_BATTERY_CHANGED.equals(intent.getAction())) return;
            final int level = intent.getIntExtra(BatteryManager.EXTRA_LEVEL, -1);
            final int scale = intent.getIntExtra(BatteryManager.EXTRA_SCALE, 100);
            if (level < 0 || scale <= 0) return;
            final int percent = Math.min(100, Math.max(0, level * 100 / scale));
            final int status = intent.getIntExtra(BatteryManager.EXTRA_STATUS, -1);
            final boolean charging = status == BatteryManager.BATTERY_STATUS_CHARGING;
            final boolean full = status == BatteryManager.BATTERY_STATUS_FULL;
            // The kind of supply the phone is on: 1 is AC, 2 is USB, 4 wireless and 8 a dock.
            final int plugged = intent.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0);
            final boolean onCable = plugged != 0;
            final int mv = intent.getIntExtra(BatteryManager.EXTRA_VOLTAGE, 0);
            final int tempC10 = intent.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0);
            // Integer.MIN_VALUE is the API's «unsupported» and it travels as one: a zero here would
            // be a measurement this phone never made (docs/85).
            int ma = Integer.MIN_VALUE;
            final BatteryManager manager = (BatteryManager) getSystemService(BATTERY_SERVICE);
            if (manager != null) {
                final int ua = manager.getIntProperty(BatteryManager.BATTERY_PROPERTY_CURRENT_NOW);
                if (ua != Integer.MIN_VALUE) ma = ua / 1000;
                // The gauge of this system counts the current negative while the cell feeds the board.
                if (!charging && !full && ma > 0) ma = -ma;
            }
            nativeBattery(percent, charging, full, onCable, mv, ma, tempC10, plugged);
        }
    };

    // **The glass of this board is the screen of the phone** (docs/85): the page keeps the 9.2 px/mm
    // of the system, so 1080 x 2400 px of phone is a sheet of 640 x 1422 px with the same
    // proportions as the screen and the phone holds it edge to edge. A board declares its glass in
    // the landscape frame —the T5S3's 960 x 540 is— and the 270 degrees the kernel turns by default
    // bring it to the portrait page of the phone.
    private String glass() {
        final DisplayMetrics dm = getResources().getDisplayMetrics();
        final float pxPerMm = (dm.xdpi > 0.0f) ? dm.xdpi / 25.4f : 160.0f / 25.4f;
        int pageW = Math.max(64, Math.round(dm.widthPixels * PX_PER_MM / pxPerMm));
        int pageH = Math.max(64, Math.round(dm.heightPixels * PX_PER_MM / pxPerMm));
        // **A glass of an odd width is half a pixel to spare** (28/12/2026): the rows of the frame are whole bytes.
        if ((pageW & 1) != 0) ++pageW;
        if ((pageH & 1) != 0) ++pageH;
        return pageH + "x" + pageW;
    }

    @Override
    protected String[] getArguments() {
        return new String[] {
            "--board", BOARD,
            "--glass", glass(),
            "--flash", disk.getAbsolutePath(),
            "--state", state.getAbsolutePath(),
            "--sd", card.getAbsolutePath(),
        };
    }

    private void prepare() {
        File files = getFilesDir();
        disk = new File(files, "disk");
        state = new File(files, "state");
        File[] media = getExternalMediaDirs();
        card = new File((media != null && media.length > 0) ? media[0] : files, "sd");
        // The marker carries the layout, and it changed four times: 1 nested `data/` one level too
        // deep, 2 is the disk with `res/` and `epub/` at its root as `make_disk.py` assembles it,
        // 3 is the splash as the drawings that it is —a `.e4` plane of the old 540 x 960 page has no
        // size in it and would be the first picture the boot finds on a page that is not its own— and
        // 4 is the tile packs of the dungeon in the disk, which the phone carries and the board keeps
        // on its card (docs/70, docs/85).
        final File marker = new File(files, ".prepared-4");
        // **And a disk copied once is a disk that never hears of a new APK** (26/12/2026): the marker only said
        // that the trees were copied, so an app changed in the repository stayed as the old copy in the phone
        // and the palette of the Tamagotchi kept its old buttons after installing the new build. The stamp is
        // the hour of the install of this package: when it moves the disk and the card are copied over the
        // old ones —copyTree writes every file and keeps the ones the assets do not carry, so what the apps
        // wrote in `/data` is still there— and the phone runs the code of the APK it has.
        final File stamp = new File(files, ".disk-stamp");
        final long installedAt = installedAt();
        final boolean newApk = stampOf(stamp) != installedAt;
        if (!marker.exists() || newApk) {
            try {
                drop_the_old_planes(new File(disk, "res/splash"));
                copyTree("disk", disk);
                if (!marker.exists() && !marker.createNewFile()) {
                    throw new IOException("cannot write the marker");
                }
                writeStamp(stamp, installedAt);
            } catch (IOException e) {
                Log.e("lunokOS", "cannot copy the disk: " + e);
            }
        }
        if (!new File(card, "decks").exists()) {
            try {
                copyTree("card", card);
            } catch (IOException e) {
                Log.e("lunokOS", "cannot copy the card: " + e);
            }
        }
        state.mkdirs();
        card.mkdirs();
        // The APK keeps no empty folders: `/data` is made here for the apps to write in.
        new File(disk, "data").mkdirs();
    }

    // The hour of the install of this APK, which moves on every `adb install` and every update of the store.
    private long installedAt() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
        } catch (PackageManager.NameNotFoundException e) {
            return 0L;
        }
    }

    private static long stampOf(File file) {
        try (BufferedReader in = new BufferedReader(new FileReader(file))) {
            final String line = in.readLine();
            return (line == null) ? 0L : Long.parseLong(line.trim());
        } catch (IOException | NumberFormatException e) {
            return 0L;
        }
    }

    private static void writeStamp(File file, long value) throws IOException {
        try (Writer out = new OutputStreamWriter(new FileOutputStream(file))) {
            out.write(Long.toString(value));
        }
    }

    private void drop_the_old_planes(File folder) {
        final File[] old = folder.listFiles();
        if (old == null) return;
        for (File file : old) {
            if (file.isFile() && file.getName().endsWith(".e4") && !file.delete()) {
                Log.e("lunokOS", "cannot drop the plane " + file);
            }
        }
    }

    private void copyTree(String asset, File target) throws IOException {
        String[] children = getAssets().list(asset);
        if (children == null || children.length == 0) {
            File parent = target.getParentFile();
            if (parent != null) parent.mkdirs();
            try (InputStream in = getAssets().open(asset);
                 OutputStream out = new FileOutputStream(target)) {
                byte[] buffer = new byte[64 * 1024];
                int read;
                while ((read = in.read(buffer)) > 0) out.write(buffer, 0, read);
            }
            return;
        }
        if (!target.mkdirs() && !target.isDirectory()) {
            throw new IOException("cannot create " + target);
        }
        for (String child : children) copyTree(asset + "/" + child, new File(target, child));
    }
}
