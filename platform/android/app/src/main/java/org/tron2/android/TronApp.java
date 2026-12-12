package org.tron2.android;

import android.app.Application;
import android.util.Log;

/**
 * The application: where a start that ends badly is turned back into the launcher.
 *
 * The game and the launcher run in one process, so a native fault of the engine kills the launcher
 * with it and the phone shows a closed window instead of the screen that explains what happened. This
 * class registers a handler for the main thread of the process: when the start of the engine ends in
 * an exception, the process dies either way, but the next start can open the launcher rather than the
 * game, and the launcher reads the fault out of the log.
 *
 * The flag is a small file in the folder of the app, because a field of a class does not survive a
 * process that the system kills.
 */
public class TronApp extends Application implements Thread.UncaughtExceptionHandler {
    private static final String TAG = "Tron2";
    static final String CRASH_FLAG = ".crashed";

    @Override
    public void onCreate() {
        super.onCreate();
        Thread.setDefaultUncaughtExceptionHandler(this);
    }

    @Override
    public void uncaughtException(Thread thread, Throwable error) {
        Log.e(TAG, "The process ended on the thread " + thread.getName(), error);
        try {
            // Two records: the engine log, which the report carries, and the flag, which tells the
            // next start to open the launcher first.
            java.io.File dir = getFilesDir();
            TronLog.writeFault(dir, TronLog.faultFromThrowable(error));
            new java.io.File(dir, CRASH_FLAG).createNewFile();
        } catch (Throwable ignored) {
            // The process is going down; a failure here would replace the reason with itself.
        }

        // The default behaviour: kill the process. The launcher comes back on the next start.
        android.os.Process.killProcess(android.os.Process.myPid());
        System.exit(10);
    }
}
