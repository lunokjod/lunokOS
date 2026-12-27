package org.lunokos.emulator;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

// **The clipboard of the phone** (26/12/2026, the owner: *«La placa android disposa del portapers d'android (has
// d'implementar poder rebre cadenes de text del portapers d'android al buffer que tingui cursor de lunokOS ("pegar" de
// tota la vida) … Aixó només ha d'estar actiu a la compilació d'android»*).
//
// Android keeps the text the person copied in the `ClipboardManager` of the system. Since Android 10 an app may read it
// only while it is in front of the person, and a finger on the page of this board is that moment: the long press of a box
// of text asks for it (docs/50, docs/85).
public final class HostClipboard {

    // **The words of the clipboard of the phone**, or null when there are none or the phone does not give them. The call
    // goes to the main thread —the clipboard is the system's and the thread of the kernel is not one Java knows— and this
    // waits for the answer because the other end is a C call that has to answer in the same turn (docs/85).
    public static String text() {
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null) return null;
        final String[] got = new String[1];
        final CountDownLatch done = new CountDownLatch(1);
        try {
            new Handler(Looper.getMainLooper()).post(new Runnable() {
                @Override
                public void run() {
                    try {
                        final ClipboardManager board =
                                (ClipboardManager) ctx.getSystemService(Context.CLIPBOARD_SERVICE);
                        if (board != null && board.hasPrimaryClip()) {
                            final ClipData clip = board.getPrimaryClip();
                            if (clip != null && clip.getItemCount() > 0) {
                                final CharSequence words = clip.getItemAt(0).coerceToText(ctx);
                                if (words != null) got[0] = words.toString();
                            }
                        }
                    } catch (RuntimeException e) {
                        android.util.Log.e("lunokOS", "cannot read the clipboard: " + e);
                    } finally {
                        done.countDown();
                    }
                }
            });
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "cannot ask for the clipboard: " + e);
            return null;
        }
        try {
            if (!done.await(2, TimeUnit.SECONDS)) {
                android.util.Log.e("lunokOS", "the phone took too long to give its clipboard");
                return null;
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return null;
        }
        return got[0];
    }
}
