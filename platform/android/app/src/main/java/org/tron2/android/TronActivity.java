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

    @Override
    protected void onCreate(android.os.Bundle savedInstanceState) {
        // The assets go to the internal files folder of the app, which is the working folder of the
        // engine: SDL_AndroidGetInternalStoragePath returns it.
        File filesDir = getFilesDir();
        try {
            stageAssets(filesDir);
        } catch (IOException e) {
            Log.e(TAG, "Cannot stage the game data into " + filesDir, e);
        }
        super.onCreate(savedInstanceState);
    }

    private void stageAssets(File filesDir) throws IOException {
        File marker = new File(filesDir, STAGE_MARKER);
        if (marker.exists()) {
            Log.i(TAG, "Game data already in " + filesDir);
            return;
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
        if (!marker.createNewFile()) {
            Log.w(TAG, "The staging marker " + marker + " exists after the copy");
        }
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
