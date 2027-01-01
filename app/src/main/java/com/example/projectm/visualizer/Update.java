package com.example.projectm.visualizer;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;
import java.util.HashSet;

/**
 * Update in the menu, as in Living Grid. Nothing is asked of the internet until the row is pressed:
 * once to look for a newer release on GitHub, once more to fetch it. Android then asks before it
 * installs. (Updater is the original app's automatic one, which stays off.)
 */
final class Update {
    private static final String TAG = "Tubeglow";
    private static final String DONE = BuildConfig.APPLICATION_ID + ".UPDATED";
    private static volatile String says = "Check now";  // what the menu shows
    private static volatile String next;                 // the newer version, once one is found
    private static volatile boolean busy;
    private static boolean listening;

    private Update() { }

    static String says() { return says; }
    static boolean isBusy() { return busy; }

    private static void say(String text) {
        if (!text.equals(says)) Log.i(TAG, "update: " + text);
        says = text;
    }

    static void press(Activity activity) {
        if (busy) return;
        busy = true;
        Context context = activity.getApplicationContext();
        String version = next;
        say(version == null ? "Checking" : "Loading");
        new Thread(() -> {
            try {
                if (version == null) look(context); else fetch(context, version);
            } catch (Exception e) {
                Log.w(TAG, "update", e);
                say(e instanceof IOException ? "No connection" : "Not installed");
            }
            busy = false;
        }, "Update").start();
    }

    private static HttpURLConnection open(String url) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        connection.setConnectTimeout(15000);
        connection.setReadTimeout(30000);
        connection.setRequestProperty("User-Agent", "Tubeglow");
        return connection;
    }

    /** The version in the address that "latest" leads to (.../tag/v0.2.0), or null. */
    static String versionIn(String address) {
        String tag = address == null ? "" : address.substring(address.lastIndexOf('/') + 1);
        return tag.matches("v\\d{1,6}(\\.\\d{1,6})*") ? tag.substring(1) : null;
    }

    /** 0.10 is newer than 0.9. */
    static int compare(String a, String b) {
        String[] x = a.split("\\."), y = b.split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            int p = i < x.length ? Integer.parseInt(x[i]) : 0, q = i < y.length ? Integer.parseInt(y[i]) : 0;
            if (p != q) return p < q ? -1 : 1;
        }
        return 0;
    }

    private static void look(Context context) throws Exception {
        HttpURLConnection connection = open(BuildConfig.RELEASES + "/latest");
        connection.setInstanceFollowRedirects(false);
        int code = connection.getResponseCode();
        String version = versionIn(connection.getHeaderField("Location"));
        connection.disconnect();
        if (version == null) throw new IOException("no release, HTTP " + code);
        String installed = context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
        if (compare(version, installed.split("-")[0]) > 0) {
            next = version;
            say("Get " + version);
        } else {
            say("Up to date");
        }
    }

    private static void fetch(Context context, String version) throws Exception {
        File file = new File(context.getCacheDir(), "update.apk");
        try {
            HttpURLConnection connection = open(BuildConfig.RELEASES + "/download/v" + version + "/Tubeglow.apk");
            if (connection.getResponseCode() != 200) throw new IOException("HTTP " + connection.getResponseCode());
            long all = connection.getContentLength(), got = 0;
            if (all > 0 && file.getParentFile().getUsableSpace() < all * 3) {  // this file, Android's copy and the app
                say("No room");
                return;
            }
            byte[] buffer = new byte[65536];
            try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(file)) {
                for (int n; (n = in.read(buffer)) > 0; ) {
                    out.write(buffer, 0, n);
                    got += n;
                    if (all > 0) says = "Loading " + got * 100 / all + "%";
                }
            }
            if (all > 0 && got != all) throw new IOException("only " + got + " of " + all);
            PackageManager packages = context.getPackageManager();
            PackageInfo fetched = packages.getPackageArchiveInfo(file.getPath(), signatureFlag());
            PackageInfo installed = packages.getPackageInfo(context.getPackageName(), signatureFlag());
            if (fetched == null || !context.getPackageName().equals(fetched.packageName)) say("Bad file");
            else if (!sameKey(fetched, installed)) say("Uninstall first");  // Android would refuse it
            else install(context, file);
        } finally {
            file.delete();
        }
    }

    @SuppressWarnings("deprecation")
    private static int signatureFlag() {
        return Build.VERSION.SDK_INT >= 28 ? PackageManager.GET_SIGNING_CERTIFICATES : PackageManager.GET_SIGNATURES;
    }

    @SuppressWarnings("deprecation")
    private static Signature[] keys(PackageInfo info) {
        if (Build.VERSION.SDK_INT < 28) return info.signatures;
        return info.signingInfo == null ? null : info.signingInfo.getApkContentsSigners();
    }

    /** True too where Android does not tell: it checks again itself. */
    private static boolean sameKey(PackageInfo a, PackageInfo b) {
        Signature[] x = keys(a), y = keys(b);
        return x == null || y == null || new HashSet<>(Arrays.asList(x)).equals(new HashSet<>(Arrays.asList(y)));
    }

    private static void install(Context context, File file) throws Exception {
        listen(context);
        PackageInstaller installer = context.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params =
                new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(context.getPackageName());
        int id = installer.createSession(params);
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(file); OutputStream out = session.openWrite("app", 0, file.length())) {
                byte[] buffer = new byte[65536];
                for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
                session.fsync(out);
            }
            say("Installing");
            int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
            session.commit(PendingIntent.getBroadcast(context, id,
                    new Intent(DONE).setPackage(context.getPackageName()), flags).getIntentSender());
        }
    }

    private static synchronized void listen(Context context) {
        if (listening) return;
        listening = true;
        BroadcastReceiver receiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context c, Intent intent) { answered(context, intent); }
        };
        if (Build.VERSION.SDK_INT >= 33) context.registerReceiver(receiver, new IntentFilter(DONE), Context.RECEIVER_NOT_EXPORTED);
        else context.registerReceiver(receiver, new IntentFilter(DONE));
    }

    @SuppressWarnings("deprecation")
    private static void answered(Context context, Intent intent) {
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        Log.i(TAG, "update: status " + status + " " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent ask = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            try {
                context.startActivity(ask.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            } catch (RuntimeException e) {
                say("Not allowed");
            }
        } else if (status == PackageInstaller.STATUS_FAILURE_ABORTED) {
            say("Get " + next);
        } else if (status == PackageInstaller.STATUS_FAILURE_CONFLICT) {
            say("Uninstall first");
        } else if (status == PackageInstaller.STATUS_FAILURE_STORAGE) {
            say("No room");
        } else if (status != PackageInstaller.STATUS_SUCCESS) {
            say("Not installed");
        }
    }
}
