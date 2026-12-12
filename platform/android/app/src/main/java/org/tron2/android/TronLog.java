package org.tron2.android;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * The trail of a run, in one file that the player sends.
 *
 * The engine cannot be debugged from a phone: it writes to stdout, which on Android goes to logcat,
 * and no app reads logcat back without a permission that a store does not grant. So the engine writes
 * to a file in the app folder (android_engine.cpp), its crash handler appends the faulting address and
 * the frames (client.cpp), and this class puts that next to the state of the data and of the device.
 */
final class TronLog {
    private static final String TAG = "Tron2";
    static final String ENGINE_LOG = "tron-log.txt";
    static final String ENGINE_LOG_OLD = "tron-log.old.txt";
    static final String REPORT = "tron-report.txt";

    private TronLog() {
    }

    /** The lines that a report of a crash opens with: the run, the data, the phone. */
    static String header(Activity activity) {
        StringBuilder sb = new StringBuilder();
        sb.append("Tron 2.0 for Android\n");
        sb.append("Time: ").append(now()).append('\n');
        sb.append("Package: ").append(activity.getPackageName()).append('\n');
        try {
            android.content.pm.PackageInfo info = activity.getPackageManager()
                    .getPackageInfo(activity.getPackageName(), 0);
            sb.append("Version: ").append(info.versionName)
                    .append(" (").append(info.versionCode).append(")\n");
        } catch (Exception e) {
            sb.append("Version: unknown (").append(e).append(")\n");
        }
        sb.append("Android: ").append(Build.VERSION.RELEASE)
                .append(" API ").append(Build.VERSION.SDK_INT).append('\n');
        sb.append("Device: ").append(Build.MANUFACTURER).append(' ').append(Build.MODEL).append('\n');
        sb.append("ABI: ").append(Build.SUPPORTED_ABIS.length > 0 ? Build.SUPPORTED_ABIS[0] : "?").append('\n');

        File dir = GameData.folder(activity);
        sb.append("Data folder: ").append(dir).append('\n');
        java.util.List<String> missing = GameData.missing(dir);
        sb.append("Data ready: ").append(missing.isEmpty() ? "yes" : "no, missing " + missing).append('\n');
        sb.append("Data size: ").append(megabytes(dir)).append(" MB\n");
        File[] files = dir.listFiles();
        if (files != null) {
            sb.append("Top level:\n");
            for (File f : files) {
                sb.append("  ").append(f.getName()).append(f.isDirectory() ? "/" : "").append('\n');
            }
        }
        sb.append('\n');
        return sb.toString();
    }

    /**
     * Writes the header and both engine logs into one file of the cache folder: the cache is the only
     * folder of the app that the provider serves, and a file there goes away with the app.
     */
    static File buildReport(Activity activity) throws IOException {
        File out = new File(activity.getCacheDir(), REPORT);
        OutputStream os = new FileOutputStream(out);
        try {
            os.write(header(activity).getBytes("UTF-8"));
            appendLog(os, new File(GameData.folder(activity), ENGINE_LOG_OLD), "previous run");
            appendLog(os, new File(GameData.folder(activity), ENGINE_LOG), "this run");
        } finally {
            os.close();
        }
        Log.i(TAG, "Report written to " + out + " (" + out.length() + " bytes)");
        return out;
    }

    private static void appendLog(OutputStream os, File log, String title) throws IOException {
        if (!log.isFile()) {
            os.write(("=== no log of " + title + " (" + log.getName() + ") ===\n\n").getBytes("UTF-8"));
            return;
        }
        os.write(("=== " + title + ": " + log.getName() + " ===\n").getBytes("UTF-8"));
        BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(log), "UTF-8"));
        try {
            String line = reader.readLine();
            while (line != null) {
                os.write(line.getBytes("UTF-8"));
                os.write('\n');
                line = reader.readLine();
            }
        } finally {
            reader.close();
        }
        os.write('\n');
    }

    /**
     * The fault line of a run that ended in a crash, or null when the log ends without one.
     *
     * The crash handler writes "LTCRASH signal=...": a clean exit has no such line, so the last run
     * tells a player who left the game from a run that fell over.
     */
    static String lastFault(File log) {
        String found = null;
        BufferedReader reader = null;
        try {
            reader = new BufferedReader(new InputStreamReader(new FileInputStream(log), "UTF-8"));
            String line = reader.readLine();
            while (line != null) {
                if (line.startsWith("LTCRASH ")) {
                    // Keep the last one: the report is of the run that just ended.
                    found = line;
                }
                line = reader.readLine();
            }
        } catch (IOException e) {
            Log.w(TAG, "Cannot read " + log + ": " + e.getMessage());
            return null;
        } finally {
            if (reader != null) {
                try {
                    reader.close();
                } catch (IOException ignored) {
                    // Nothing to do: the read is over either way.
                }
            }
        }
        return found;
    }

    /** True when the engine wrote anything at all: the game was started at least once. */
    static boolean hasEngineLog(Activity activity) {
        return new File(GameData.folder(activity), ENGINE_LOG).isFile();
    }

    /** Opens the share sheet with the report attached. */
    static void share(Activity activity) throws IOException {
        File report = buildReport(activity);
        Uri uri = TronLogProvider.uriFor(report.getName());
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("text/plain");
        send.putExtra(Intent.EXTRA_STREAM, uri);
        send.putExtra(Intent.EXTRA_SUBJECT, "Tron 2.0 for Android: log");
        send.putExtra(Intent.EXTRA_TEXT, header(activity));
        send.setClipData(ClipData.newRawUri("log", uri));
        send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        activity.startActivity(Intent.createChooser(send, "Send the log"));
    }

    private static long megabytes(File dir) {
        long total = 0;
        File[] files = dir.listFiles();
        if (files == null) {
            return 0;
        }
        for (File f : files) {
            total += f.isDirectory() ? megabytes(f) : f.length();
        }
        return total / (1024 * 1024);
    }

    private static String now() {
        return new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US).format(new Date());
    }
}
