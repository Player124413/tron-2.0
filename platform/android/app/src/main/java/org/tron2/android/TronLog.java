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
import java.util.List;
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

        // The reason is the first thing that a person needs, so it comes right after the state of the
        // data. Without it a report is a page of "Data ready: yes" and nothing else.
        List<String> fault = lastFaultLines(new File(dir, ENGINE_LOG));
        if (fault.isEmpty()) {
            sb.append("Last error: none recorded\n\n");
        } else {
            sb.append("Last error:\n");
            for (String line : fault) {
                sb.append(line).append('\n');
            }
            sb.append('\n');
        }
        // Keep font diagnostics in the shared text as well as in the attached full report.
        File log = new File(dir, ENGINE_LOG);
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(
                new FileInputStream(log), "UTF-8"))) {
            String line;
            int count = 0;
            while ((line = reader.readLine()) != null && count < 30) {
                if (line.startsWith("LTFONT:")) {
                    sb.append(line).append('\n');
                    count++;
                }
            }
            if (count > 0) sb.append('\n');
        } catch (IOException ignored) {
            // The engine may not have started yet.
        }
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

    /** The first lines of the report, for the body of the message. */
    private static String readHead(File report) throws IOException {
        StringBuilder sb = new StringBuilder();
        BufferedReader reader = new BufferedReader(new InputStreamReader(new FileInputStream(report), "UTF-8"));
        try {
            String line = reader.readLine();
            // Keep the diagnostics even when the game folder has many files; avoid Android's
            // transaction size limit for unusually large engine logs.
            while (line != null && sb.length() + line.length() < 64000) {
                sb.append(line).append('\n');
                line = reader.readLine();
            }
            if (line != null) sb.append("[report truncated here; see attached file]\n");
        } finally {
            reader.close();
        }
        return sb.toString();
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
        List<String> lines = lastFaultLines(log);
        return lines.isEmpty() ? null : lines.get(0);
    }

    /**
     * Every line of the last fault of a run, or an empty list when the log ends without one.
     *
     * A fault of the engine is one line; a fault of the Java side runs on over the frames of its stack,
     * which start with two spaces. Only the last block is kept: a report is of the run that just ended.
     */
    static List<String> lastFaultLines(File log) {
        List<String> block = new java.util.ArrayList<String>();
        List<String> last = new java.util.ArrayList<String>();
        BufferedReader reader = null;
        try {
            reader = new BufferedReader(new InputStreamReader(new FileInputStream(log), "UTF-8"));
            String line = reader.readLine();
            while (line != null) {
                if (line.startsWith("LTCRASH ")) {
                    last = new java.util.ArrayList<String>(block);
                    block.clear();
                    block.add(line);
                } else if (!block.isEmpty() && line.startsWith("  ")) {
                    block.add(line);
                } else if (!block.isEmpty()) {
                    last = new java.util.ArrayList<String>(block);
                    block.clear();
                }
                line = reader.readLine();
            }
            if (!block.isEmpty()) {
                last = block;
            }
        } catch (IOException e) {
            Log.w(TAG, "Cannot read " + log + ": " + e.getMessage());
            return new java.util.ArrayList<String>();
        } finally {
            if (reader != null) {
                try {
                    reader.close();
                } catch (IOException ignored) {
                    // Nothing to do: the read is over either way.
                }
            }
        }
        return last;
    }

    /**
     * Appends a fault of the Java side to the engine log.
     *
     * The two faults land in one file because the person who reads it holds one phone, and a report
     * that says where a start stopped is worth more than two files that nobody knows to look for.
     */
    static void writeFault(File folder, String line) throws IOException {
        if (line == null || folder == null) {
            return;
        }
        File log = new File(folder, ENGINE_LOG);
        FileOutputStream out = new FileOutputStream(log, true);
        try {
            out.write(("LTCRASH " + line + "\n").getBytes("UTF-8"));
        } finally {
            out.close();
        }
    }

    /** One line for a throwable: its class, its message and the first frames of its stack. */
    static String faultFromThrowable(Throwable error) {
        if (error == null) {
            return null;
        }
        StringBuilder sb = new StringBuilder();
        sb.append("java ").append(error.getClass().getName());
        if (error.getMessage() != null) {
            sb.append(": ").append(error.getMessage());
        }
        StackTraceElement[] frames = error.getStackTrace();
        int n = Math.min(frames.length, 12);
        for (int i = 0; i < n; i++) {
            sb.append("\n  #").append(i).append(' ').append(frames[i].toString());
        }
        Throwable cause = error.getCause();
        if (cause != null && cause != error) {
            sb.append("\n  caused by ").append(cause.getClass().getName());
            if (cause.getMessage() != null) {
                sb.append(": ").append(cause.getMessage());
            }
        }
        return sb.toString();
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
        // The body carries the head of the report as well: a person who reads the message before the
        // attachment sees the reason without opening anything.
        send.putExtra(Intent.EXTRA_TEXT, readHead(report));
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
