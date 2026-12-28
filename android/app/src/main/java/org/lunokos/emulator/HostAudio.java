package org.lunokos.emulator;

import android.Manifest;
import android.content.Context;
import java.io.File;
import android.content.pm.PackageManager;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.os.Build;

// **The microphone of the phone** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop tinguis
// l'audio (mono) l'envíes a deepseek»*).
//
// **Two recorders, one for each phone** (27/12/2026): from Android 10 (API 29) on, a `MediaRecorder` writes **Ogg Opus**
// —the container a voice note of WhatsApp or Telegram carries, forty kilobytes for fifteen seconds instead of four
// hundred and eighty— straight to a file, which is what the speech service takes; before that a `AudioRecord` of a
// thread of its own gives the samples of a WAV, mono and sixteen bits at sixteen thousand hertz (docs/85, docs/86).
public final class HostAudio {

    private static final Object LOCK = new Object();
    private static AudioRecord recorder;
    private static MediaRecorder ogg;
    private static File ogg_file;
    private static Thread worker;
    private static byte[] store;
    private static volatile int filled;
    private static volatile int read_at;
    private static volatile boolean running;

    // **Whether this phone records Ogg Opus**: `OutputFormat.OGG` —«Opus data in a Ogg container»— and `AudioEncoder.OPUS`
    // came with Android 10, and there is no Opus encoder to ask for before it (docs/85, docs/86).
    public static boolean usesOgg() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q;
    }

    // **Whether this app holds the permission of the microphone**: without it the recorder opens nothing and the page
    // has to ask the person for it (docs/85).
    public static boolean allowed() {
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null) return false;
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.M) return true;
        return ctx.checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED;
    }

    // **Open the recorder**: `maxBytes` is the ceiling of what is kept, the room the kernel gave for the recording, and
    // `hz` the rate of a WAV (docs/85).
    public static boolean start(int hz, int maxBytes) {
        stop();
        if (hz <= 0 || maxBytes <= 0) return false;
        if (usesOgg()) return start_ogg(maxBytes);
        final int least = AudioRecord.getMinBufferSize(hz, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT);
        if (least <= 0) {
            android.util.Log.e("lunokOS", "this phone cannot record at " + hz + " Hz");
            return false;
        }
        try {
            // **`VOICE_RECOGNITION` and not `MIC`**: it is the source Android tunes for a recogniser —the gain comes up and
            // the noise of the room goes down, with no echo canceller cutting the voice of the person— and it is what a
            // voice note of the phone uses. `MIC` is the fallback of a phone that will not open it (docs/85, docs/86).
            AudioRecord one = new AudioRecord(MediaRecorder.AudioSource.VOICE_RECOGNITION, hz,
                    AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, Math.max(least, 4096));
            if (one.getState() != AudioRecord.STATE_INITIALIZED) {
                one.release();
                one = new AudioRecord(MediaRecorder.AudioSource.MIC, hz, AudioFormat.CHANNEL_IN_MONO,
                        AudioFormat.ENCODING_PCM_16BIT, Math.max(least, 4096));
            }
            if (one.getState() != AudioRecord.STATE_INITIALIZED) {
                one.release();
                android.util.Log.e("lunokOS", "the microphone did not come up");
                return false;
            }
            final AudioRecord the_one = one;
            synchronized (LOCK) {
                recorder = the_one;
                store = new byte[maxBytes];
                filled = 0;
                read_at = 0;
                running = true;
                the_one.startRecording();
                worker = new Thread(new Runnable() {
                    @Override
                    public void run() {
                        final byte[] piece = new byte[2048];
                        while (running) {
                            final int got = the_one.read(piece, 0, piece.length);
                            if (got <= 0) continue;
                            synchronized (LOCK) {
                                if (store == null) break;
                                final int room = store.length - filled;
                                final int keep = Math.min(room, got);
                                if (keep > 0) {
                                    System.arraycopy(piece, 0, store, filled, keep);
                                    filled += keep;
                                }
                                if (filled >= store.length) break;
                            }
                        }
                    }
                }, "lunokOS-mic");
                worker.start();
            }
            return true;
        } catch (RuntimeException e) {
            android.util.Log.e("lunokOS", "the microphone could not be opened: " + e);
            return false;
        }
    }

    // **The recorder of Ogg Opus**: the file is written while the person speaks and the container is only whole when the
    // recorder closes, so nothing is handed to the kernel until `stop` (docs/85, docs/86).
    private static boolean start_ogg(int maxBytes) {
        final Context ctx = org.libsdl.app.SDLActivity.getContext();
        if (ctx == null) return false;
        try {
            final File file = new File(ctx.getCacheDir(), "voice.ogg");
            if (file.exists() && !file.delete()) return false;
            final MediaRecorder one =
                    (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) ? new MediaRecorder(ctx) : new MediaRecorder();
            one.setAudioSource(MediaRecorder.AudioSource.VOICE_RECOGNITION);
            one.setOutputFormat(MediaRecorder.OutputFormat.OGG);
            one.setAudioEncoder(MediaRecorder.AudioEncoder.OPUS);
            one.setAudioChannels(1);
            // **Twenty-four kilobits a second**: a voice note of the phone, forty-five kilobytes for fifteen seconds, and
            // the encoder of Opus works at forty-eight thousand hertz inside whatever rate is asked of it (docs/86).
            one.setAudioEncodingBitRate(24000);
            one.setAudioSamplingRate(16000);
            // **Fifteen seconds at most, from the recorder and not only from the page** (28/12/2026): a page that
            // stalled left the phone recording until somebody stopped it (docs/85, docs/86).
            one.setMaxDuration(15000);
            one.setOutputFile(file.getAbsolutePath());
            one.prepare();
            one.start();
            synchronized (LOCK) {
                ogg = one;
                ogg_file = file;
                store = new byte[maxBytes];
                filled = 0;
                read_at = 0;
                running = true;
            }
            return true;
        } catch (Exception e) {
            android.util.Log.e("lunokOS", "the Opus recorder did not open: " + e);
            return false;
        }
    }

    // **The file of the recording, once the recorder has closed**: the whole of it goes into the array the kernel reads,
    // from its first byte (docs/85, docs/86).
    private static void read_the_file(File file) {
        if (file == null || !file.exists()) {
            android.util.Log.e("lunokOS", "the recorder left no file");
            return;
        }
        java.io.FileInputStream in = null;
        try {
            final int room;
            synchronized (LOCK) {
                room = (store == null) ? 0 : store.length;
            }
            if (room <= 0) return;
            // **No more than the room the kernel gave** (28/12/2026): the array of the whole file is the memory of the
            // app for a recording nobody can read past its ceiling (docs/85).
            final int want = (int) Math.min(file.length(), (long) room);
            in = new java.io.FileInputStream(file);
            final byte[] all = new byte[want];
            int got = 0;
            while (got < all.length) {
                final int one = in.read(all, got, all.length - got);
                if (one <= 0) break;
                got += one;
            }
            synchronized (LOCK) {
                if (store == null) return;
                final int keep = Math.min(got, store.length);
                System.arraycopy(all, 0, store, 0, keep);
                filled = keep;
                read_at = 0;
            }
        } catch (Exception e) {
            android.util.Log.e("lunokOS", "the recording could not be read: " + e);
        } finally {
            if (in != null) {
                try {
                    in.close();
                } catch (Exception e) {
                    android.util.Log.e("lunokOS", "the recording stayed open: " + e);
                }
            }
            file.delete();
        }
    }

    // **What has been said since the last call**: the bytes are handed over as they come and the ceiling is the array the
    // caller gave — the kernel asks for a page of samples and gets what there is, never a wait (docs/85).
    public static int read(byte[] out) {
        if (out == null || out.length == 0) return 0;
        synchronized (LOCK) {
            if (store == null) return 0;
            final int have = filled - read_at;
            if (have <= 0) return 0;
            final int keep = Math.min(have, out.length);
            System.arraycopy(store, read_at, out, 0, keep);
            read_at += keep;
            return keep;
        }
    }

    public static void stop() {
        final AudioRecord one;
        final MediaRecorder the_ogg;
        final File the_file;
        final Thread thread;
        synchronized (LOCK) {
            one = recorder;
            the_ogg = ogg;
            the_file = ogg_file;
            thread = worker;
            recorder = null;
            ogg = null;
            ogg_file = null;
            worker = null;
            running = false;
        }
        if (the_ogg != null) {
            try {
                the_ogg.stop();
            } catch (RuntimeException e) {
                android.util.Log.e("lunokOS", "the recorder of Opus was not recording: " + e);
            }
            the_ogg.release();
            read_the_file(the_file);
        }
        // **The thread is read to its end before the recorder is given back** (28/12/2026): it may be inside `read`
        // of the native object that `release` frees (docs/85).
        if (one != null) {
            try {
                one.stop();
            } catch (IllegalStateException e) {
                android.util.Log.e("lunokOS", "the microphone was not recording: " + e);
            }
        }
        if (thread != null && thread != Thread.currentThread()) {
            try {
                thread.join(500);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        }
        if (one != null) {
            try {
                one.release();
            } catch (RuntimeException e) {
                android.util.Log.e("lunokOS", "the microphone stayed open: " + e);
            }
        }
    }
}
