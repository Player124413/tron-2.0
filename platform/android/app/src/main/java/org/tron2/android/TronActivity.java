package org.tron2.android;

import android.content.res.AssetManager;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

/**
 * The activity of Tron 2.0: SDLActivity, with the game data staged out of the APK.
 *
 * The engine opens its files with relative names (engine.rez, game.rez, Movies/DisnLogo.bik, ...) and
 * also writes next to them (saves, profiles, the cache). The APK is read only, so the assets are
 * copied into the internal files folder of the app before the engine starts. SDL_AndroidGetInternalStoragePath
 * gives that folder to the engine, which starts there.
 *
 * The copy happens once per version of the package, on a marker file. The data can be a gigabyte, so
 * it is done before the first frame, with the system showing the splash of the app.
 */
public class TronActivity extends SDLActivity {
    private static final String TAG = "Tron2";
    private static final String STAGE_MARKER = ".assets-staged";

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
     * stageAssets filled.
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

    // Set when the data could not be staged. SDL starts its native thread from onResume, so onResume
    // holds it back and shows the reason instead of letting the engine exit on a splash screen.
    private String mStartupError;

    @Override
    protected void onCreate(android.os.Bundle savedInstanceState) {
        // The assets go to the internal files folder of the app, which is the working folder of the
        // engine: SDL_AndroidGetInternalStoragePath returns it.
        File filesDir = getFilesDir();
        try {
            stageAssets(filesDir);
        } catch (IOException e) {
            Log.e(TAG, "Cannot stage the game data into " + filesDir, e);
            mStartupError = "Cannot prepare the game data in " + filesDir + ": " + e.getMessage();
        }
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onResume() {
        if (mStartupError != null) {
            // No super.onResume(): without it SDL never creates its thread, and the engine never runs
            // with an empty resource list, which is an exit that the system reports as a crash.
            final String message = mStartupError;
            mStartupError = null;
            showStartupError(message);
            return;
        }
        super.onResume();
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

    // The archives the client asks for at startup, and the ones that a package built with
    // TRON_NO_RETAIL=1 does not have.
    private static final String[] REQUIRED_REZ = {
            "GameDLL.rez", "Gamep3.rez", "Gamep4.rez", "gamep5.rez", "gamep6.rez"};

    private void stageAssets(File filesDir) throws IOException {
        File marker = new File(filesDir, STAGE_MARKER);
        if (marker.exists() && missingArchives(filesDir).isEmpty()) {
            Log.i(TAG, "Game data already in " + filesDir);
            return;
        }
        if (marker.exists()) {
            // A package without the data wrote the marker as well, so the copy has to be redone once
            // the package has the archives.
            Log.w(TAG, "The marker is there but the archives are not, staging again");
            marker.delete();
        }

        AssetManager assets = getAssets();
        // The build stages the retail data and the configuration as top level entries of assets/:
        // the archives (engine.rez, ...), Movies/, Profiles/ and autoexec.cfg.
        List<String> roots = new ArrayList<String>();
        String[] top = assets.list("");
        if (top != null) {
            for (String name : top) {
                roots.add(name);
            }
        }
        Log.i(TAG, "Staging " + roots.size() + " entries of the package into " + filesDir);
        for (String root : roots) {
            copy(assets, root, filesDir);
        }

        // A package built with TRON_NO_RETAIL=1 holds the engine only, and the client needs these
        // archives before the first frame: say so instead of ending in a native exit.
        List<String> missing = missingArchives(filesDir);
        if (!missing.isEmpty()) {
            throw new IOException("this package has no game data (missing " + missing
                    + "). Build it with TRON_GAME_DIR pointing at the retail folder.");
        }
        if (!marker.createNewFile()) {
            Log.w(TAG, "The staging marker " + marker + " exists after the copy");
        }
    }

    private static List<String> missingArchives(File filesDir) {
        List<String> missing = new ArrayList<String>();
        for (String name : REQUIRED_REZ) {
            if (!new File(filesDir, name).isFile()) {
                missing.add(name);
            }
        }
        return missing;
    }

    // Copy one asset tree. AssetManager has no walk of its own: list() of a folder gives its entries,
    // and list() of a file gives an empty array. A folder of the package always has at least one entry
    // (the build makes no empty folders), so an empty list means a file.
    private void copy(AssetManager assets, String path, File destDir) throws IOException {
        String[] children = assets.list(path);
        if (children != null && children.length > 0) {
            File dir = new File(destDir, path);
            if (!dir.isDirectory() && !dir.mkdirs()) {
                throw new IOException("Cannot make " + dir);
            }
            for (String child : children) {
                copy(assets, path + "/" + child, destDir);
            }
            return;
        }
        copyFile(assets, path, new File(destDir, path));
    }

    private void copyFile(AssetManager assets, String path, File out) throws IOException {
        File parent = out.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
            throw new IOException("Cannot make " + parent);
        }
        InputStream in = assets.open(path);
        OutputStream os = new FileOutputStream(out);
        try {
            byte[] buffer = new byte[1 << 16];
            int n;
            while ((n = in.read(buffer)) > 0) {
                os.write(buffer, 0, n);
            }
        } finally {
            try {
                in.close();
            } finally {
                os.close();
            }
        }
    }
}
