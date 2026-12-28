package org.lunokos.emulator;

import android.accessibilityservice.AccessibilityService;
import android.content.ComponentName;
import android.graphics.Rect;
import android.os.Bundle;
import android.view.accessibility.AccessibilityNodeInfo;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.hardware.HardwareBuffer;
import android.os.Build;
import android.provider.Settings;
import android.text.TextUtils;
import android.view.Display;
import android.view.accessibility.AccessibilityEvent;

import java.io.ByteArrayOutputStream;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;

// The accessibility service of the phone for the `android-device` model (26/12/2026, the owner: *«pots implementar
// AccessibilityService.takeScreenshot() accesible a Lua ?»*).
//
// Android opens one door to the screen of the whole device and it is not a permission of an app: it is an
// `AccessibilityService`, which the person turns on in the settings of the system and which the system binds. From there
// `takeScreenshot` gives a picture of what the phone is showing, which is the only way to photograph another app
// (docs/50, docs/85).
//
// The picture crosses to the native side as the bytes of a PNG, a piece at a time, and the kernel writes them into a file:
// a screen of a phone is a megabyte or two and the board that this emulator stands in for does not hold that much.
public final class HostAccessibility extends AccessibilityService {
    // **The bound service**, which is the one that can take the picture: the system makes one and this is the one it
    // is now. Null while the person has not turned the service on (docs/85).
    private static volatile HostAccessibility live;

    // **The thread the callback of `takeScreenshot` arrives on**: it is given by the caller and not the main thread,
    // because the thread of the kernel is waiting for the picture and a callback in the main thread would be a
    // deadlock on a phone that is busy (docs/85).
    private static final ExecutorService worker = Executors.newSingleThreadExecutor();

    // **Whether the person turned this service on**: the list of accessibility services is a string of component names
    // separated by colons, and this app is one of them when its own name is in it.
    public static boolean enabled(Context context) {
        if (context == null) return false;
        final String flat = Settings.Secure.getString(context.getContentResolver(),
                "enabled_accessibility_services");
        if (TextUtils.isEmpty(flat)) return false;
        final ComponentName mine = new ComponentName(context, HostAccessibility.class);
        for (String name : flat.split(":")) {
            final ComponentName other = ComponentName.unflattenFromString(name);
            if (other != null && other.equals(mine)) return true;
        }
        return false;
    }

    // **Whether the service is on now**, asked with the context of SDL, which is the one the kernel has (docs/85).
    public static boolean isOn() {
        return enabled(org.libsdl.app.SDLActivity.getContext());
    }

    // **Whether the phone can give a picture of its screen**: Android 11 (API 30) is where `takeScreenshot` appeared,
    // and the service has to be bound —what its `canTakeScreenshot` declares and the person has turned on—.
    public static boolean canShot() {
        return Build.VERSION.SDK_INT >= 30 && live != null;
    }

    // **Whether Android has the service bound right now** (27/12/2026, found on the phone as *«l'app phoneui funcionava
    // ahir, ara no»*): the switch of the settings can say «on» and the system have the service in its list of crashed
    // ones —the process was killed, and a crashed service is not bound again until the person turns the switch off and
    // on— (docs/85, docs/86).
    public static boolean bound() {
        return live != null;
    }

    // **The page of Android's settings where the person turns the service on**, so a page of this board can send them
    // there without knowing where Android keeps it.
    public static void ask(Context context) {
        if (context == null) return;
        try {
            final Intent intent = new Intent(Settings.ACTION_ACCESSIBILITY_SETTINGS);
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot open the accessibility settings: " + e);
        }
    }

    // **The same door, asked from the thread of the kernel** (docs/85).
    public static boolean openSettings() {
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null) return false;
        ask(ctx);
        return true;
    }

    // **A picture of the screen of the phone, in PNG**, or null when it could not be taken: Android gives the pixels in
    // a `HardwareBuffer` and a callback on the thread it is told, and this waits for it because the other end is a C
    // call that has to answer (docs/85).
    public static byte[] screenshot() {
        final HostAccessibility service = live;
        if (service == null || Build.VERSION.SDK_INT < 30) return null;
        final CountDownLatch done = new CountDownLatch(1);
        final byte[][] picture = new byte[1][];
        try {
            service.takeScreenshot(Display.DEFAULT_DISPLAY, worker, new AccessibilityService.TakeScreenshotCallback() {
                @Override
                public void onSuccess(AccessibilityService.ScreenshotResult result) {
                    try {
                        picture[0] = pngOf(result);
                    } catch (RuntimeException e) {
                        android.util.Log.e("lunokOS", "the screen did not become a PNG: " + e);
                    } finally {
                        done.countDown();
                    }
                }

                @Override
                public void onFailure(int errorCode) {
                    android.util.Log.e("lunokOS", "the phone did not give its screen: " + errorCode);
                    done.countDown();
                }
            });
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot ask for the screen: " + e);
            return null;
        }
        try {
            if (!done.await(5, TimeUnit.SECONDS)) {
                android.util.Log.e("lunokOS", "the phone took too long to give its screen");
                return null;
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return null;
        }
        return picture[0];
    }

    // **The pixels as the file of a picture**: the `HardwareBuffer` is wrapped by a `Bitmap` —no copy of the screen— and
    // the PNG is written out of it. The buffer is closed here and not by the garbage collector: it is the memory of the
    // whole screen and a phone keeps a few of them.
    private static byte[] pngOf(AccessibilityService.ScreenshotResult result) {
        final HardwareBuffer buffer = result.getHardwareBuffer();
        if (buffer == null) return null;
        Bitmap bitmap = null;
        try {
            bitmap = Bitmap.wrapHardwareBuffer(buffer, result.getColorSpace());
            if (bitmap == null) return null;
            final ByteArrayOutputStream out = new ByteArrayOutputStream(1 << 20);
            if (!bitmap.compress(Bitmap.CompressFormat.PNG, 100, out)) return null;
            return out.toByteArray();
        } finally {
            if (bitmap != null) bitmap.recycle();
            buffer.close();
        }
    }

    // **The tree of the window in front of the phone** (27/12/2026, the owner: *«Usem les funcions d'asistencia d'android
    // per obtenir l'estructura de les apps i poder interactuar amb els controls UI enviant-los events»*): what the phone
    // says of the screen of the app that is in front —one record per control, its rectangle and what it can be told to
    // do— in the text that `hal/accessibility.h` describes (docs/30, docs/50, docs/85).
    //
    // **The traversal is the one the actions use**: the identifier of a node is its place in this walk, so a page that
    // reads the tree and asks for the third node of it is asking for the same control when the phone has not changed
    // (docs/50).
    private static final int kMostNodes = 400;
    private static final int kMostDepth = 40;

    public static byte[] tree() {
        final HostAccessibility service = live;
        if (service == null) return null;
        AccessibilityNodeInfo root = null;
        try {
            root = service.getRootInActiveWindow();
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot read the window in front: " + e);
            return null;
        }
        if (root == null) return null;
        final StringBuilder out = new StringBuilder(4096);
        out.append("w=");
        out.append(packageOf(root));
        out.append('\n');
        walk(root, -1, 0, out, new int[] {0});
        try {
            root.recycle();
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "the root of the tree stayed open: " + e);
        }
        return out.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8);
    }

    private static String packageOf(AccessibilityNodeInfo node) {
        final CharSequence name = node.getPackageName();
        return (name == null) ? "" : name.toString();
    }

    // **The text of a field of a record**: a tab and a return inside it are escaped, because a line of the tree is a node
    // and nothing else (docs/50).
    private static void appendText(StringBuilder out, CharSequence value) {
        if (value == null) return;
        final String text = value.toString();
        for (int i = 0; i < text.length(); ++i) {
            final char c = text.charAt(i);
            if (c == '\\') {
                out.append("\\\\");
            } else if (c == '\t') {
                out.append("\\t");
            } else if (c == '\n') {
                out.append("\\n");
            } else if (c == '\r') {
                out.append("\\r");
            } else {
                out.append(c);
            }
        }
    }

    private static String flagsOf(AccessibilityNodeInfo node) {
        final StringBuilder flags = new StringBuilder(12);
        if (node.isClickable()) flags.append('c');
        if (node.isLongClickable()) flags.append('l');
        if (node.isEnabled()) flags.append('e');
        if (node.isCheckable()) flags.append('k');
        if (node.isChecked()) flags.append('v');
        if (node.isScrollable()) flags.append('s');
        if (node.isFocusable()) flags.append('f');
        if (node.isFocused()) flags.append('F');
        if (node.isEditable()) flags.append('d');
        if (node.isSelected()) flags.append('S');
        if (node.isVisibleToUser()) flags.append('V');
        if (node.isPassword()) flags.append('p');
        return flags.toString();
    }

    private static void walk(AccessibilityNodeInfo node, int parent, int depth, StringBuilder out, int[] count) {
        if (node == null || count[0] >= kMostNodes || depth > kMostDepth) return;
        final int id = count[0]++;
        final Rect box = new Rect();
        node.getBoundsInScreen(box);
        out.append(id).append('\t').append(parent).append('\t').append(depth).append('\t');
        appendText(out, node.getClassName());
        out.append('\t');
        appendText(out, node.getText());
        out.append('\t');
        appendText(out, node.getContentDescription());
        out.append('\t');
        appendText(out, node.getViewIdResourceName());
        out.append('\t');
        out.append(box.left).append('\t').append(box.top).append('\t');
        out.append(box.width()).append('\t').append(box.height()).append('\t');
        out.append(flagsOf(node)).append('\n');
        final int children = node.getChildCount();
        for (int i = 0; i < children && count[0] < kMostNodes; ++i) {
            AccessibilityNodeInfo child = null;
            try {
                child = node.getChild(i);
            } catch (RuntimeException e) {
                continue;
            }
            if (child == null) continue;
            walk(child, id, depth + 1, out, count);
            try {
                child.recycle();
            } catch (RuntimeException e) {
                android.util.Log.e("lunokOS", "a node of the tree stayed open: " + e);
            }
        }
    }

    // **The node whose identifier the tree gave**: the same walk with the same limits, which is what makes an identifier
    // mean anything at all (docs/50).
    private static AccessibilityNodeInfo nodeAt(AccessibilityNodeInfo node, int wanted, int depth, int[] seen) {
        if (node == null || seen[0] > wanted || depth > kMostDepth) return null;
        final int id = seen[0]++;
        if (id == wanted) return node;
        final int children = node.getChildCount();
        for (int i = 0; i < children; ++i) {
            if (seen[0] > wanted) break;
            AccessibilityNodeInfo child = null;
            try {
                child = node.getChild(i);
            } catch (RuntimeException e) {
                continue;
            }
            if (child == null) continue;
            final AccessibilityNodeInfo found = nodeAt(child, wanted, depth + 1, seen);
            if (found != null) {
                // **The path down is given back and the node that was asked for stays** (28/12/2026): Android only
                // frees these native objects on `recycle` before API 33 (docs/85).
                if (found != child) child.recycle();
                return found;
            }
            child.recycle();
        }
        return null;
    }

    // **An action on a control of the phone**: `what` is the order of `hal::AccessAction` —0 click, 1 long click, 2 set the
    // text, 3 and 4 scroll, 5 the focus— and the words come as the bytes of the glass, which are Latin-1 (docs/50,
    // docs/85). **A node that is not clickable lends the action to the first ancestor that is**, which is how a person
    // presses a row that is drawn as text inside a button (docs/85).
    public static boolean act(int id, int what, byte[] words) {
        final HostAccessibility service = live;
        if (service == null) return false;
        AccessibilityNodeInfo root = null;
        try {
            root = service.getRootInActiveWindow();
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot read the window in front: " + e);
            return false;
        }
        if (root == null) return false;
        AccessibilityNodeInfo node = nodeAt(root, id, 0, new int[] {0});
        if (node == null) {
            android.util.Log.e("lunokOS", "the node " + id + " is not in the tree any more");
            root.recycle();
            return false;
        }
        boolean ok = false;
        AccessibilityNodeInfo chosen = node;
        final java.util.List<AccessibilityNodeInfo> kin = new java.util.ArrayList<>();
        try {
            if (what == 0 && !node.isClickable()) {
                AccessibilityNodeInfo up = node;
                for (int level = 0; level < 6 && up != null; ++level) {
                    AccessibilityNodeInfo parent = up.getParent();
                    if (parent == null) break;
                    kin.add(parent);
                    if (parent.isClickable()) {
                        chosen = parent;
                        break;
                    }
                    up = parent;
                }
            }
            switch (what) {
                case 0:
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_CLICK);
                    break;
                case 1:
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_LONG_CLICK);
                    break;
                case 2: {
                    final Bundle args = new Bundle();
                    // **The words of the glass are Latin-1**, one byte a letter: decoded as UTF-8 an `é` would come
                    // out as two broken letters (docs/30, docs/85).
                    final String text = (words == null) ? ""
                            : new String(words, java.nio.charset.StandardCharsets.ISO_8859_1);
                    args.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE, text);
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_SET_TEXT, args);
                    break;
                }
                case 3:
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_SCROLL_FORWARD);
                    break;
                case 4:
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD);
                    break;
                case 5:
                    ok = chosen.performAction(AccessibilityNodeInfo.ACTION_FOCUS);
                    break;
                default:
                    ok = false;
                    break;
            }
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "the phone refused the action: " + e);
            ok = false;
        } finally {
            for (AccessibilityNodeInfo one : kin) one.recycle();
            if (node != root) node.recycle();
            root.recycle();
        }
        return ok;
    }

    // **An action of the system**: the order of `hal::AccessGlobal` —0 back, 1 home, 2 recent apps, 3 the shade— (docs/50,
    // docs/85).
    public static boolean global(int what) {
        final HostAccessibility service = live;
        if (service == null) return false;
        final int action;
        switch (what) {
            case 0: action = GLOBAL_ACTION_BACK; break;
            case 1: action = GLOBAL_ACTION_HOME; break;
            case 2: action = GLOBAL_ACTION_RECENTS; break;
            case 3: action = GLOBAL_ACTION_NOTIFICATIONS; break;
            default: return false;
        }
        try {
            return service.performGlobalAction(action);
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "the phone refused the action of the system: " + e);
            return false;
        }
    }

    @Override
    public void onServiceConnected() {
        super.onServiceConnected();
        live = this;
    }

    @Override
    public boolean onUnbind(Intent intent) {
        // **A service the system took back is not the bound one** (28/12/2026): the person who turns the switch off
        // has to hear that Android no longer has it (docs/85).
        if (live == this) live = null;
        return super.onUnbind(intent);
    }

    @Override
    public void onDestroy() {
        if (live == this) live = null;
        super.onDestroy();
    }

    @Override
    public void onInterrupt() {
        // The service of a board does not speak, so there is no speech of it to interrupt.
    }

    @Override
    public void onAccessibilityEvent(AccessibilityEvent event) {
        // **The windows of the phone are not read yet**: the service is turned on for the picture of its screen, and an
        // event that nobody reads costs nothing here (docs/50, docs/85).
    }
}
