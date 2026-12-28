package org.lunokos.emulator;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.KeyStore;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;

import javax.net.ssl.HostnameVerifier;
import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLException;
import javax.net.ssl.SSLSocketFactory;
import javax.net.ssl.TrustManager;
import javax.net.ssl.TrustManagerFactory;
import javax.net.ssl.X509TrustManager;

// The client of the emulator on Android (docs/85): the HTTP the apps of the board ask for —which on
// the ESP32 is `esp_http_client` and on the PC is `curl`— is here the phone's own stack, because an
// APK has no `curl` to run. The native side calls `fetch` from its own thread, the body goes to the
// file it names —what `curl -o` writes— and the answer is the HTTP status, or one of the negative
// causes below. The certificates are the system's trust store, the pin of `cert_pem` or, when the
// caller asked for it, none at all.
public final class HostHttp {
    // The causes, in the same order as `lib/hal_emulator/include/emu/hosthttp.h`.
    public static final int CONNECT_FAILED = -1;
    public static final int TLS_FAILED = -2;
    public static final int TOO_BIG = -3;
    public static final int FILE_FAILED = -4;

    private static final int MOST_REDIRECTS = 10;

    private HostHttp() {}

    // **There is a network in the phone** (docs/85): the radio of the board has none of its own, so
    // this is what its `wifi_state` answers — the network the requests of the apps really go out on.
    public static boolean online() {
        final android.content.Context context = org.libsdl.app.SDLActivity.getContext();
        if (context == null) return false;
        final android.net.ConnectivityManager manager =
                (android.net.ConnectivityManager) context.getSystemService(android.content.Context.CONNECTIVITY_SERVICE);
        if (manager == null) return false;
        if (android.os.Build.VERSION.SDK_INT >= 23) {
            final android.net.Network network = manager.getActiveNetwork();
            if (network == null) return false;
            final android.net.NetworkCapabilities caps = manager.getNetworkCapabilities(network);
            return caps != null && caps.hasCapability(android.net.NetworkCapabilities.NET_CAPABILITY_INTERNET);
        }
        final android.net.NetworkInfo info = manager.getActiveNetworkInfo();
        return info != null && info.isConnected();
    }

    // **A POST that carries something** (26/12/2026): the body and the headers, each header as the pair of an array of
    // `Name: value` —what an API of a language model asks for—. The two can be empty when the POST is a command.
    public static int fetch(String url, String userAgent, boolean post, boolean insecure,
                            String certPath, int timeoutMs, long ceiling, String outPath,
                            byte[] body, String[] headers) {
        final File target = new File(outPath);
        try {
            final SSLSocketFactory pinned = (certPath != null && certPath.length() > 0)
                    ? trustOnly(certPath) : null;
            String at = url;
            for (int hop = 0; hop <= MOST_REDIRECTS; hop++) {
                final URL parsed = new URL(at);
                final HttpURLConnection conn = (HttpURLConnection) parsed.openConnection();
                // **Every way out of a hop gives the connection back** (28/12/2026): an exception in the middle of a
                // request —a time out, a refused write— left the socket open until the collector saw it (docs/85).
                try {
                    conn.setConnectTimeout(timeoutMs);
                    conn.setReadTimeout(timeoutMs);
                    // The hops are followed here and not by the class: it refuses to go from https to
                    // http, and the board's client follows the ten the emulator's curl follows.
                    conn.setInstanceFollowRedirects(false);
                    conn.setUseCaches(false);
                    conn.setRequestProperty("User-Agent", userAgent);
                    // **The headers the caller named**, each one as `Name: value` (docs/85).
                    if (headers != null) {
                        for (String one : headers) {
                            if (one == null) continue;
                            final int colon = one.indexOf(':');
                            if (colon <= 0) continue;
                            conn.setRequestProperty(one.substring(0, colon).trim(), one.substring(colon + 1).trim());
                        }
                    }
                    if (conn instanceof HttpsURLConnection) {
                        final HttpsURLConnection https = (HttpsURLConnection) conn;
                        if (pinned != null) {
                            https.setSSLSocketFactory(pinned);
                            https.setHostnameVerifier(anyName);
                        } else if (insecure) {
                            https.setSSLSocketFactory(trustAnything());
                            https.setHostnameVerifier(anyName);
                        }
                    }
                    byte[] payload = null;
                    if (post) {
                        conn.setRequestMethod("POST");
                        conn.setDoOutput(true);
                        // **The bytes of the page, as they came** (27/12/2026): the body of a POST is bytes and a JSON of
                        // the service is UTF-8, so nothing is re-encoded here —a `String` of Java could not even carry
                        // a byte that is not UTF-8— (docs/85).
                        payload = (body != null) ? body : new byte[0];
                        // **A POST with a body or without one** (26/12/2026): the length is said and the bytes are written
                        // before the answer is asked for, which is what `HttpURLConnection` wants (docs/30, docs/85).
                        conn.setFixedLengthStreamingMode(payload.length);
                        try (java.io.OutputStream into = conn.getOutputStream()) {
                            into.write(payload);
                        }
                    }
                    final int code = conn.getResponseCode();
                    if (code < 0) return CONNECT_FAILED;
                    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                        final String location = conn.getHeaderField("Location");
                        if (location == null || location.length() == 0) return CONNECT_FAILED;
                        at = new URL(parsed, location).toString();
                        continue;
                    }
                    InputStream answer = null;
                    try {
                        answer = conn.getInputStream();
                    } catch (IOException e) {
                        // A page that is not a 2xx has its words in the error stream, and the board reads
                        // them the same way (docs/30).
                        answer = conn.getErrorStream();
                    }
                    final int failed = copy(answer, target, ceiling);
                    return (failed != 0) ? failed : code;
                } finally {
                    conn.disconnect();
                }
            }
            return CONNECT_FAILED;
        } catch (SSLException e) {
            return TLS_FAILED;
        } catch (Exception e) {
            return CONNECT_FAILED;
        }
    }

    // The body to the file the native side will read, up to the ceiling the caller gave: a page that
    // goes past it is the `kTooBig` of the board and not a file half written (docs/30, docs/85).
    private static int copy(InputStream body, File target, long ceiling) {
        try (InputStream in = (body != null) ? body : new ByteArrayInputStream(new byte[0]);
             OutputStream out = new FileOutputStream(target)) {
            final byte[] buffer = new byte[8192];
            long total = 0;
            int got;
            while ((got = in.read(buffer)) > 0) {
                total += got;
                if (total > ceiling) {
                    out.close();
                    target.delete();
                    return TOO_BIG;
                }
                out.write(buffer, 0, got);
            }
            return 0;
        } catch (IOException e) {
            return FILE_FAILED;
        }
    }

    private static final HostnameVerifier anyName = (hostname, session) -> true;

    // **The certificate is not checked, and the encryption stays**: it is `-k` of the emulator's curl
    // and `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY` of the board (docs/30, docs/85).
    private static SSLSocketFactory trustAnything() throws Exception {
        final TrustManager[] managers = new TrustManager[] { new X509TrustManager() {
            @Override
            public void checkClientTrusted(X509Certificate[] chain, String authType) {}

            @Override
            public void checkServerTrusted(X509Certificate[] chain, String authType) {}

            @Override
            public X509Certificate[] getAcceptedIssuers() {
                return new X509Certificate[0];
            }
        } };
        final SSLContext context = SSLContext.getInstance("TLS");
        context.init(null, managers, null);
        return context.getSocketFactory();
    }

    // **The certificate that is expected and no other**: what `cert_pem` does on the board with the
    // self-signed camera (docs/47, docs/85).
    private static SSLSocketFactory trustOnly(String certPath) throws Exception {
        final CertificateFactory factory = CertificateFactory.getInstance("X.509");
        final X509Certificate cert;
        try (InputStream in = new FileInputStream(certPath)) {
            cert = (X509Certificate) factory.generateCertificate(in);
        }
        final KeyStore store = KeyStore.getInstance(KeyStore.getDefaultType());
        store.load(null, null);
        store.setCertificateEntry("expected", cert);
        final TrustManagerFactory managers =
                TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm());
        managers.init(store);
        final SSLContext context = SSLContext.getInstance("TLS");
        context.init(null, managers.getTrustManagers(), null);
        return context.getSocketFactory();
    }
}
