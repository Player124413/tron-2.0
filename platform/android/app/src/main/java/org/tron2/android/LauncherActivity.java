package org.tron2.android;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.util.List;
import java.util.Locale;

/**
 * The first screen: it puts the data of the game into the folder of the engine, then starts the game.
 *
 * The package of the build server has no data of the retail game in it, so a phone that installs the
 * APK alone has nothing to play. This screen asks for the folder of Tron 2.0 on the phone (the system
 * document picker, no storage permission), copies it into the internal folder of the app, and starts
 * the game. A package that was built with the data in its assets skips the screen: TronActivity asks
 * GameData first and starts the engine when the files are there.
 */
public class LauncherActivity extends Activity {
    private static final String TAG = "Tron2";
    private static final int REQUEST_TREE = 1;

    private TextView mStatus;
    private TextView mDetail;
    private ProgressBar mProgress;
    private Button mPick;
    private Button mStart;
    private Button mShare;
    private final Handler mUi = new Handler(Looper.getMainLooper());

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();
        refresh();
    }

    @Override
    protected void onResume() {
        super.onResume();
        refresh();
        checkLastGameExit();
    }

    private void buildUi() {
        int pad = dp(24);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER_HORIZONTAL);
        root.setBackgroundColor(Color.rgb(12, 16, 24));
        root.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("Tron 2.0");
        title.setTextColor(Color.rgb(120, 235, 255));
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 34);
        title.setGravity(Gravity.CENTER);
        title.setPadding(0, 0, 0, dp(8));
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Point the game at the folder of Tron 2.0 on this device. "
                + "The files are copied into the app, once.");
        subtitle.setTextColor(Color.rgb(190, 200, 215));
        subtitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        subtitle.setGravity(Gravity.CENTER);
        subtitle.setPadding(0, 0, 0, dp(20));
        root.addView(subtitle);

        mStatus = new TextView(this);
        mStatus.setTextColor(Color.WHITE);
        mStatus.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        mStatus.setGravity(Gravity.CENTER);
        mStatus.setPadding(0, 0, 0, dp(8));
        root.addView(mStatus);

        mProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        mProgress.setMax(1000);
        mProgress.setVisibility(View.GONE);
        root.addView(mProgress, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(8)));

        mDetail = new TextView(this);
        mDetail.setTextColor(Color.rgb(150, 160, 175));
        mDetail.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        mDetail.setGravity(Gravity.CENTER);
        mDetail.setPadding(0, dp(8), 0, dp(20));
        root.addView(mDetail);

        mPick = new Button(this);
        mPick.setText("Choose the folder of Tron 2.0");
        mPick.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                        | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
                try {
                    startActivityForResult(intent, REQUEST_TREE);
                } catch (android.content.ActivityNotFoundException e) {
                    // A device without a document provider: the paper trail is the log.
                    setStatus("This device has no folder picker", "Install a file manager, or copy the "
                            + "game with 'adb push' into " + GameData.folder(LauncherActivity.this));
                }
            }
        });
        root.addView(mPick, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        mStart = new Button(this);
        mStart.setText("Start the game");
        mStart.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                startActivity(new Intent(LauncherActivity.this, TronActivity.class));
                finish();
            }
        });
        LinearLayout.LayoutParams startParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        startParams.topMargin = dp(12);
        root.addView(mStart, startParams);

        // The log is the only thing that tells a developer what a phone did: the button is on the first
        // screen, in both states, and sends the report directly.
        mShare = new Button(this);
        mShare.setText("Share log");
        mShare.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                shareLog();
            }
        });
        LinearLayout.LayoutParams shareParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        shareParams.topMargin = dp(8);
        root.addView(mShare, shareParams);

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.rgb(12, 16, 24));
        scroll.addView(root);
        setContentView(scroll);
    }

    /** The state of the folder: either the game can start, or the screen says what is missing. */
    private void refresh() {
        File dir = GameData.folder(this);
        // A folder that was copied before the check existed, or by a tool that keeps the case of
        // Windows, carries Game.rez where the engine opens game.rez. Fix that first: it costs one
        // listing, and it repairs a gigabyte that is already there instead of asking for a second one.
        GameData.normalizeNames(dir);

        List<String> missing = GameData.missing(dir);
        if (missing.isEmpty()) {
            setStatus("The game data is ready", dir.toString());
            mPick.setText("Replace the game data");
            mStart.setVisibility(View.VISIBLE);
            mPick.setVisibility(View.VISIBLE);
            return;
        }
        String hint = GameData.hint(missing);
        setStatus("The game data is missing", "Not found in " + dir + ": "
                + GameData.describe(missing) + (hint == null ? "" : "\n\n" + hint));
        mPick.setVisibility(View.VISIBLE);
        mStart.setVisibility(View.GONE);
    }

    /**
     * The game ended, and the way it ended says whether the player should worry.
     *
     * TronActivity starts the engine, which leaves no message of its own on a fault: the process dies
     * and the screen goes back here. A run that stopped cleanly is the player leaving the game; a run
     * whose log ends in a fault line is a crash, and the screen says so and points at Share log.
     */
    private void checkLastGameExit() {
        File dir = GameData.folder(this);
        File flag = new File(dir, TronApp.CRASH_FLAG);
        File log = new File(dir, TronLog.ENGINE_LOG);

        String fault = log.isFile() ? TronLog.lastFault(log) : null;
        if (fault == null && !flag.exists()) {
            return;
        }
        // The flag is cleared by a successful start, not here: the screen keeps the reason across a
        // rotation and across the visit that sends the report, and a start that works is what says
        // that the reason is old.

        if (fault == null) {
            setStatus("The last start ended with an error", "The engine left no message. "
                    + "Send the log: it holds what ran before the end.");
        } else {
            // The first line names the fault; the rest is the stack, which belongs in the report and
            // not on a phone screen.
            int end = fault.indexOf('\n');
            String first = end < 0 ? fault : fault.substring(0, end);
            setStatus("The last start ended with an error", first
                    + "\n\nSend the log: the button below writes it and opens the share sheet.");
        }
        mShare.setText("Share log (the game crashed)");
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_TREE) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        if (resultCode != RESULT_OK || data == null) {
            return;
        }
        if (!GameData.takePermission(this, data)) {
            return;
        }
        final android.net.Uri tree = data.getData();
        setStatus("Copying the game", "This can take a few minutes: Tron 2.0 is about a gigabyte");
        mPick.setVisibility(View.GONE);
        mStart.setVisibility(View.GONE);
        mProgress.setVisibility(View.VISIBLE);
        mProgress.setProgress(0);

        // A gigabyte of files: never on the thread of the UI.
        new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    GameData.importTree(LauncherActivity.this, tree, new GameData.Progress() {
                        @Override
                        public void onProgress(final long bytes, final String name) {
                            mUi.post(new Runnable() {
                                @Override
                                public void run() {
                                    // The progress bar has no total to compare with: it shows the
                                    // megabytes that landed, and the name of the last file.
                                    int mb = (int) (bytes / (1024 * 1024));
                                    mProgress.setProgress(Math.min(mProgress.getMax(), mb));
                                    mDetail.setText(String.format(Locale.US, "%d MB  %s", mb, name));
                                }
                            });
                        }
                    });
                    mUi.post(new Runnable() {
                        @Override
                        public void run() {
                            mProgress.setVisibility(View.GONE);
                            refresh();
                        }
                    });
                } catch (final IOException e) {
                    Log.e(TAG, "Import failed", e);
                    mUi.post(new Runnable() {
                        @Override
                        public void run() {
                            mProgress.setVisibility(View.GONE);
                            setStatus("The copy did not finish", e.getMessage());
                            mPick.setVisibility(View.VISIBLE);
                        }
                    });
                }
            }
        }, "TronImport").start();
    }

    private void shareLog() {
        try {
            TronLog.share(this);
        } catch (IOException e) {
            Log.e(TAG, "Cannot build the log", e);
            setStatus("Cannot read the log", e.getMessage());
        } catch (android.content.ActivityNotFoundException e) {
            setStatus("No app to send the log with", "The log is written to " + getCacheDir());
        }
    }

    /** Called by TronActivity when the engine gets as far as its loop: the old fault is history. */
    static void clearFaultFlag(Activity activity) {
        new File(GameData.folder(activity), TronApp.CRASH_FLAG).delete();
    }

    private void setStatus(String status, String detail) {
        mStatus.setText(status);
        mDetail.setText(detail == null ? "" : detail);
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density);
    }
}
