package org.tron2.android;

import android.content.Intent;
import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.IOException;
import java.util.List;

/**
 * The game: SDLActivity, with the engine started in the folder that holds the data.
 *
 * The engine opens its files with relative names (engine.rez, game.rez, Movies/DisnLogo.bik, ...) and
 * also writes next to them (saves, profiles, the cache). The package is read only, so the data lives in
 * the internal files folder of the app, which is the working folder of the engine:
 * SDL_AndroidGetInternalStoragePath returns it.
 *
 * The data comes from the assets of the package (build.sh with TRON_GAME_DIR) or from the phone
 * (LauncherActivity, which copies the folder that the player picks). Without it the engine exits
 * before its first frame, so this activity shows the launcher instead of starting it.
 */
public class TronActivity extends SDLActivity {
    private static final String TAG = "Tron2";

    @Override
    protected String getMainSharedObject() {
        return getContext().getApplicationInfo().nativeLibraryDir + "/libmain.so";
    }

    @Override
    protected String[] getLibraries() {
        return new String[]{"SDL2", "main"};
    }

    /**
     * The arguments of the engine, the same ones that tools/release/linux-launcher.sh passes on the
     * desktop. Without them the client sees an empty resource list, CClientMgr::Init answers
     * LT_NOGAMERESOURCES and the process ends before the first frame: the app looks like it crashes
     * on the splash screen.
     *
     * The archives are relative names, and the engine opens them in the internal files folder that
     * GameData filled.
     */
    @Override
    protected String[] getArguments() {
        return new String[]{
                "-rez", "GameDLL.rez",
                "-rez", "Gamep3.rez",
                "-rez", "Gamep4.rez",
                "-rez", "gamep5.rez",
                "-rez", "gamep6.rez"
        };
    }

    // Set when the engine cannot start. SDL creates its native thread in onResume, so onResume holds
    // it back and shows the reason instead of letting the engine exit on a splash screen.
    private String mStartupError;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        File dir = GameData.folder(this);

        // The data that the build put into the package, if any. A package built without it has none.
        try {
            GameData.stageFromAssets(this, dir);
        } catch (IOException e) {
            Log.e(TAG, "Cannot stage the game data into " + dir, e);
            mStartupError = "Cannot prepare the game data in " + dir + ": " + e.getMessage();
        }

        if (mStartupError == null) {
            List<String> missing = GameData.missing(dir);
            if (!missing.isEmpty()) {
                // No data: no reason to start the engine, which would exit before its first frame. The
                // launcher copies the files and comes back here.
                Log.i(TAG, "No game data yet: " + missing + ", asking the launcher");
                startActivity(new Intent(this, LauncherActivity.class));
                finish();
                return;
            }
        }

        super.onCreate(savedInstanceState);
    }

    /**
     * A start that is still alive after twenty seconds is a start that worked: the engine loop is
     * running, so the fault of an older run stops being the answer to "what went wrong".
     */
    private final Runnable mClearOldFault = new Runnable() {
        @Override
        public void run() {
            LauncherActivity.clearFaultFlag(TronActivity.this);
            Log.i(TAG, "The engine is up: the old fault is cleared");
        }
    };

    @Override
    protected void onResume() {
        if (mStartupError != null) {
            // No super.onResume(): without it SDL never creates its thread, and the engine never runs
            // with an incomplete set of archives, which is an exit that the system reports as a crash.
            final String message = mStartupError;
            mStartupError = null;
            showStartupError(message);
            return;
        }
        super.onResume();
        getWindow().getDecorView().postDelayed(mClearOldFault, 20000);
    }

    @Override
    protected void onPause() {
        getWindow().getDecorView().removeCallbacks(mClearOldFault);
        super.onPause();
    }

    /** Shows the reason on the device: a native exit has no message of its own. */
    private void showStartupError(final String message) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                new android.app.AlertDialog.Builder(TronActivity.this)
                        .setTitle("Tron 2.0")
                        .setMessage(message)
                        .setPositiveButton("Exit", new android.content.DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(android.content.DialogInterface dialog, int which) {
                                finish();
                            }
                        })
                        .show();
            }
        });
    }
}
