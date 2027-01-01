package org.nolf.game;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.math.BigInteger;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLConnection;
import java.nio.charset.StandardCharsets;
import java.security.KeyFactory;
import java.security.MessageDigest;
import java.security.Signature;
import java.security.spec.RSAPublicKeySpec;
import java.util.Scanner;

/**
 * M-P1-43 (docs/MODERN.md): a newer version from this project's releases page,
 * as native/plat/nolfplat_update.cpp for the PC, which says why it is safe.
 * Besides, Android itself only takes an app signed as this one is, and no older.
 */
final class Updater {
    interface Found { void on(boolean there); }
    interface Say { void on(String text, boolean failed); }

    private static final String PAGE = "https://github.com/GenWorldOfficial/nolfsrc-android/releases";
    private final Activity app;
    private final String page;
    String version = "", online = "", note = "";
    boolean needed;
    private String file = "", hash = "";
    private long size;
    private volatile boolean stop;
    private Say say;
    private BroadcastReceiver answer;
    private boolean asked;      // for the permission to install

    Updater(Activity app, String page) {
        this.app = app;
        this.page = page != null ? page : PAGE;
    }

    /** UpdateCheck in the game's settings: 1 unless it says 0. */
    static boolean wanted(File dir) {
        try (Scanner s = new Scanner(new File(dir, "autoexec.cfg"), "ISO-8859-1")) {
            while (s.hasNextLine())
                if (s.nextLine().trim().toLowerCase().matches("\"updatecheck\"\\s+\"0(\\.0*)?\""))
                    return false;
        } catch (Exception e) { }
        return true;
    }

    private static long number(String v) {
        if (!v.matches("\\d{1,6}\\.\\d{1,6}\\.\\d{1,6}"))
            return 0;
        long n = 0;
        for (String p : v.split("\\."))
            n = n << 20 | Long.parseLong(p);
        return n;
    }

    private static byte[] bytes(String hex) {
        if (hex.length() % 2 != 0 || !hex.matches("[0-9a-f]+"))
            return new byte[0];
        byte[] b = new byte[hex.length() / 2];
        for (int i = 0; i < b.length; i++)
            b[i] = (byte) Integer.parseInt(hex.substring(i * 2, i * 2 + 2), 16);
        return b;
    }

    private InputStream open(String url) throws Exception {
        URLConnection c = new URL(url).openConnection();
        c.setConnectTimeout(6000);
        c.setReadTimeout(15000);
        c.setUseCaches(false);
        if (c instanceof HttpURLConnection && ((HttpURLConnection) c).getResponseCode() != 200)
            throw new Exception("the page answered " + ((HttpURLConnection) c).getResponseCode());
        return c.getInputStream();
    }

    private boolean signed(String text, String signature) throws Exception {
        String key;
        try (Scanner s = new Scanner(app.getAssets().open("update.key"), "US-ASCII")) {
            key = s.next();
        }
        Signature v = Signature.getInstance("SHA256withRSA");
        v.initVerify(KeyFactory.getInstance("RSA").generatePublic(
            new RSAPublicKeySpec(new BigInteger(1, bytes(key)), BigInteger.valueOf(65537))));
        v.update(text.getBytes(StandardCharsets.ISO_8859_1));
        return v.verify(bytes(signature));
    }

    private boolean read() throws Exception {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        try (InputStream in = open(page + "/latest/download/NOLF-Update.txt")) {
            byte[] b = new byte[4096];
            for (int n; (n = in.read(b)) > 0 && all.size() <= 16384; )
                all.write(b, 0, n);
        }
        String list = all.toString("ISO-8859-1");
        int at = list.lastIndexOf("\nsignature ");
        if (all.size() > 16384 || at < 0 || !list.startsWith("NOLF update 1\n") || !list.endsWith("\n"))
            throw new Exception("the list is not one");
        String text = list.substring(0, at + 1);
        if (!signed(text, list.substring(at + 11, list.length() - 1)))
            throw new Exception("the list is not signed with this project's key");
        String system = app.getPackageName().equals("org.nolf.vr") ? "quest" : "android";
        for (String l : text.split("\n")) {
            if (l.startsWith("version "))
                version = l.substring(8);
            else if (l.startsWith("online "))
                online = l.substring(7);
            else if (l.startsWith("note "))
                note = l.substring(5);
            String[] p = l.split(" ");
            if (p.length == 5 && p[0].equals("file") && p[1].equals(system)) {
                if (!p[2].matches("[A-Za-z0-9_][A-Za-z0-9._-]{0,59}") || !p[4].matches("[0-9a-f]{64}"))
                    throw new Exception("the list makes no sense");
                file = p[2];
                size = Long.parseLong(p[3]);
                hash = p[4];
            }
        }
        long mine = number(app.getPackageManager().getPackageInfo(app.getPackageName(), 0).versionName);
        if (file.isEmpty() || size <= 0 || size > 1 << 30 || mine == 0 || number(version) <= mine)
            return false;
        needed = number(online) > mine;
        return true;
    }

    /** Answers on the screen's thread, once, within a few seconds. */
    void look(Found found) {
        android.os.Handler h = new android.os.Handler(app.getMainLooper());
        boolean[] told = { false };
        new Thread(() -> {
            boolean there = false;
            try {
                there = read();
                android.util.Log.i("nolf", there ? "nolf: version " + version + " is there" : "nolf: no newer version");
            } catch (Exception e) {
                android.util.Log.i("nolf", "nolf: no newer version: " + e.getMessage());
            }
            boolean t = there;
            h.post(() -> { if (!told[0]) { told[0] = true; found.on(t); } });
        }).start();
        h.postDelayed(() -> { if (!told[0]) { told[0] = true; found.on(false); } }, 3500);
    }

    void stop() {
        stop = true;
        if (answer != null)
            app.unregisterReceiver(answer);
        answer = null;
    }

    private void tell(String text, boolean failed) {
        app.runOnUiThread(() -> { if (!stop) say.on(text, failed); });
    }

    void load(Say s) {
        say = s;
        stop = false;
        if (!app.getPackageManager().canRequestPackageInstalls()) {
            if (asked) {
                tell("Without that permission it cannot be installed from here.", true);
                asked = false;
                return;
            }
            asked = true;
            say.on("On the next screen, allow this app to install updates, then come back.", false);
            try {
                app.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + app.getPackageName())));
            } catch (Exception e) {
                tell("This device does not let an app install updates.", true);
            }
            return;
        }
        asked = false;
        say.on("Downloading...", false);
        new Thread(this::get).start();
    }

    /** The player is back from the system's screen. */
    void back() {
        if (asked)
            load(say);
    }

    private void get() {
        File to = new File(app.getCacheDir(), "update.apk");
        PackageInstaller.Session session = null;
        try {
            try (InputStream in = open(page + "/download/native-" + version + "/" + file); OutputStream out = new FileOutputStream(to)) {
                byte[] b = new byte[1 << 16];
                long all = 0;
                int seen = -1;
                for (int n; (n = in.read(b)) > 0; ) {
                    all += n;
                    if (stop || all > size)
                        throw new Exception("the download did not finish");
                    out.write(b, 0, n);
                    if (all * 100 / size != seen)
                        tell("Downloading... " + (seen = (int) (all * 100 / size)) + " %", false);
                }
            }
            PackageInstaller installer = app.getPackageManager().getPackageInstaller();
            PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            p.setAppPackageName(app.getPackageName());
            p.setSize(size);
            if (Build.VERSION.SDK_INT >= 31)
                p.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
            int id = installer.createSession(p);
            session = installer.openSession(id);
            // what is given to Android is what is looked at
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            long all = 0;
            try (InputStream in = new FileInputStream(to); OutputStream out = session.openWrite("nolf", 0, size)) {
                byte[] b = new byte[1 << 16];
                for (int n; (n = in.read(b)) > 0; all += n) {
                    sha.update(b, 0, n);
                    out.write(b, 0, n);
                }
                session.fsync(out);
            }
            if (all != size || !MessageDigest.isEqual(sha.digest(), bytes(hash)))
                throw new Exception("the download is not what it should be");
            if (stop)
                throw new Exception("stopped");
            tell("Installing... The game closes when it is done: then start it again.", false);
            String name = app.getPackageName() + ".UPDATED";
            answer = new BroadcastReceiver() {
                @Override
                public void onReceive(Context c, Intent i) {
                    int n = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                    if (n == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                        Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
                        try {
                            app.startActivity(ask);
                        } catch (Exception e) {
                            tell("Android's own question could not be shown.", true);
                        }
                    } else if (n != PackageInstaller.STATUS_SUCCESS)
                        tell(n == PackageInstaller.STATUS_FAILURE_ABORTED ? "It was not installed." : "It was not installed: "
                             + i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE), true);
                }
            };
            if (Build.VERSION.SDK_INT >= 33)
                app.registerReceiver(answer, new IntentFilter(name), Context.RECEIVER_NOT_EXPORTED);
            else
                app.registerReceiver(answer, new IntentFilter(name));
            session.commit(PendingIntent.getBroadcast(app, id, new Intent(name).setPackage(app.getPackageName()),
                PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)).getIntentSender());
            session.close();
        } catch (Exception e) {
            android.util.Log.i("nolf", "nolf: no update: " + e);
            if (session != null)
                session.abandon();
            tell("It was not installed: " + e.getMessage() + ".", true);
        } finally {
            to.delete();
        }
    }
}
