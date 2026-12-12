package org.tron2.android;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.res.AssetManager;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/**
 * The files of the game in the internal folder of the app.
 *
 * The engine opens its files by relative names (engine.rez, GameDLL.rez, Movies/DisnLogo.bik, ...) and
 * writes next to them (saves, profiles, the cache). The package is read only, so the data lives in
 * getFilesDir() and the engine starts there.
 *
 * There are two ways in: the build can put the data into the assets of the package (build.sh with
 * TRON_GAME_DIR), and the player can pick the retail folder on the phone (LauncherActivity, through the
 * document picker of the system, which grants access without any storage permission).
 */
final class GameData {
    private static final String TAG = "Tron2";
    private static final String STAGE_MARKER = ".assets-staged";

    /**
     * The archives the client opens, with the exact case that the engine asks for. build.sh lower cases
     * the four that the client opens itself and keeps the names of the patches, and this list is the
     * same. A file system of a phone is case sensitive, so the name on the phone has to be that one.
     */
    static final String[] REQUIRED = {
            "engine.rez", "game.rez", "game2.rez", "sound.rez",
            "GameDLL.rez", "Gamep3.rez", "Gamep4.rez", "gamep5.rez", "gamep6.rez",
            "autoexec.cfg"};

    /** The spellings of those files in a retail folder of Windows. */
    private static final String[][] ALIASES = {
            {"engine.rez", "Engine.REZ", "ENGINE.REZ"},
            {"game.rez", "Game.REZ", "GAME.REZ"},
            {"game2.rez", "Game2.REZ", "GAME2.REZ"},
            {"sound.rez", "Sound.REZ", "SOUND.REZ"},
            {"GameDLL.rez", "GAMEDLL.REZ", "gamedll.rez"},
            {"Gamep3.rez", "GAMEP3.REZ", "gamep3.rez"},
            {"Gamep4.rez", "GAMEP4.REZ", "gamep4.rez"},
            {"gamep5.rez", "GAMEP5.REZ", "Gamep5.rez"},
            {"gamep6.rez", "GAMEP6.REZ", "Gamep6.rez"},
            {"autoexec.cfg", "AUTOEXEC.CFG", "Autoexec.cfg"}};

    /** Called on the worker thread while the files are copied. */
    interface Progress {
        void onProgress(long bytes, String name);
    }

    private GameData() {
    }

    static File folder(Activity activity) {
        return activity.getFilesDir();
    }

    /** The required files that are not in the folder, in the order of {@link #REQUIRED}. */
    static List<String> missing(File dir) {
        List<String> out = new ArrayList<String>();
        for (String name : REQUIRED) {
            if (!new File(dir, name).isFile()) {
                out.add(name);
            }
        }
        return out;
    }

    static boolean isReady(File dir) {
        return missing(dir).isEmpty();
    }

    /**
     * Copies the data that the build put into the assets, once. A package made with TRON_NO_RETAIL=1
     * has none, and then this does nothing: the player imports the data on the phone instead.
     */
    static void stageFromAssets(Activity activity, File dir) throws IOException {
        AssetManager assets = activity.getAssets();
        String[] top = assets.list("");
        if (top == null || top.length == 0) {
            Log.i(TAG, "The package carries no game data: the launcher imports it");
            return;
        }

        File marker = new File(dir, STAGE_MARKER);
        if (marker.exists() && isReady(dir)) {
            Log.i(TAG, "Game data already in " + dir);
            return;
        }

        Log.i(TAG, "Staging " + top.length + " entries of the package into " + dir);
        for (String name : top) {
            copyAsset(assets, name, dir);
        }
        normalizeNames(dir);
        marker.createNewFile();
    }

    // AssetManager has no walk of its own: list() of a folder gives its entries, and list() of a file
    // gives an empty array. A folder of the package always has at least one entry.
    private static void copyAsset(AssetManager assets, String path, File destDir) throws IOException {
        String[] children = assets.list(path);
        if (children != null && children.length > 0) {
            File dir = new File(destDir, path);
            if (!dir.isDirectory() && !dir.mkdirs()) {
                throw new IOException("Cannot make " + dir);
            }
            for (String child : children) {
                copyAsset(assets, path + "/" + child, destDir);
            }
            return;
        }
        File out = new File(destDir, path);
        File parent = out.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
            throw new IOException("Cannot make " + parent);
        }
        InputStream in = assets.open(path);
        try {
            writeTo(in, out);
        } finally {
            in.close();
        }
    }

    /**
     * Copies a folder that the player picked in the document picker, and everything under it.
     *
     * The picker gives a tree, and the player may pick the folder of the game itself or a folder above
     * it, so the base of the copy is the deepest folder of the tree that holds the archives: the copy
     * keeps the layout under that base and the engine finds its files at the top of getFilesDir().
     */
    static void importTree(Activity activity, Uri treeUri, Progress progress) throws IOException {
        ContentResolver resolver = activity.getContentResolver();
        String rootId = DocumentsContract.getTreeDocumentId(treeUri);

        String baseId = findBase(resolver, treeUri, rootId);
        if (baseId == null) {
            throw new IOException("no engine.rez or GameDLL.rez in the folder you picked, or in its "
                    + "sub folders: pick the folder of Tron 2.0, the one that holds engine.rez");
        }

        File dir = folder(activity);
        Log.i(TAG, "Importing the tree " + treeUri + " from " + baseId + " into " + dir);
        importFolder(resolver, treeUri, baseId, "", dir, progress, new long[]{0});
        normalizeNames(dir);
    }

    // The deepest folder of the tree that holds an archive. A retail install keeps the files in the
    // folder itself, and a copy of it may sit under the folder that the player picked.
    private static String findBase(ContentResolver resolver, Uri treeUri, String dirId) {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, dirId);
        List<Child> list = children(resolver, children);
        for (Child c : list) {
            if (!c.isDir && isArchive(c.name)) {
                return dirId;
            }
        }
        for (Child c : list) {
            if (c.isDir) {
                String found = findBase(resolver, treeUri, c.id);
                if (found != null) {
                    return found;
                }
            }
        }
        return null;
    }

    private static boolean isArchive(String name) {
        String lower = name.toLowerCase(Locale.ROOT);
        return lower.endsWith(".rez");
    }

    private static void importFolder(ContentResolver resolver, Uri treeUri, String dirId, String path,
                                     File dir, Progress progress, long[] copied) throws IOException {
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, dirId);
        for (Child c : children(resolver, childrenUri)) {
            String childPath = path.isEmpty() ? c.name : path + "/" + c.name;
            if (c.isDir) {
                File sub = new File(dir, childPath);
                if (!sub.isDirectory() && !sub.mkdirs()) {
                    throw new IOException("Cannot make " + sub);
                }
                importFolder(resolver, treeUri, c.id, childPath, dir, progress, copied);
                continue;
            }
            File out = new File(dir, childPath);
            File parent = out.getParentFile();
            if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
                throw new IOException("Cannot make " + parent);
            }
            Uri doc = DocumentsContract.buildDocumentUriUsingTree(treeUri, c.id);
            InputStream in = resolver.openInputStream(doc);
            if (in == null) {
                throw new IOException("Cannot open " + childPath);
            }
            try {
                copied[0] += writeTo(in, out);
            } finally {
                in.close();
            }
            if (progress != null) {
                progress.onProgress(copied[0], childPath);
            }
        }
    }

    private static final class Child {
        final String id;
        final String name;
        final boolean isDir;

        Child(String id, String name, boolean isDir) {
            this.id = id;
            this.name = name;
            this.isDir = isDir;
        }
    }

    private static List<Child> children(ContentResolver resolver, Uri childrenUri) {
        List<Child> out = new ArrayList<Child>();
        Cursor c = resolver.query(childrenUri, new String[]{
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE}, null, null, null);
        if (c == null) {
            return out;
        }
        try {
            while (c.moveToNext()) {
                String id = c.getString(0);
                String name = c.getString(1);
                String mime = c.getString(2);
                if (id == null || name == null) {
                    continue;
                }
                out.add(new Child(id, name, DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)));
            }
        } finally {
            c.close();
        }
        return out;
    }

    /**
     * The engine asks for its archives by fixed names, and a folder of Windows carries them in another
     * case. A phone is case sensitive, so every file that matches an alias is renamed to the name of
     * {@link #REQUIRED}.
     */
    static void normalizeNames(File dir) {
        for (int i = 0; i < REQUIRED.length; i++) {
            File wanted = new File(dir, REQUIRED[i]);
            if (wanted.isFile()) {
                continue;
            }
            for (String alias : ALIASES[i]) {
                File source = new File(dir, alias);
                if (source.isFile()) {
                    if (source.renameTo(wanted)) {
                        Log.i(TAG, "Renamed " + alias + " to " + REQUIRED[i]);
                    } else {
                        Log.w(TAG, "Cannot rename " + source + " to " + wanted);
                    }
                    break;
                }
            }
        }
    }

    private static long writeTo(InputStream in, File out) throws IOException {
        long total = 0;
        OutputStream os = new FileOutputStream(out);
        try {
            byte[] buffer = new byte[1 << 16];
            int n;
            while ((n = in.read(buffer)) > 0) {
                os.write(buffer, 0, n);
                total += n;
            }
        } finally {
            os.close();
        }
        return total;
    }

    /** True when the picker granted a tree that the app may read without asking again. */
    static boolean takePermission(Activity activity, Intent data) {
        Uri treeUri = data.getData();
        if (treeUri == null) {
            return false;
        }
        try {
            activity.getContentResolver().takePersistableUriPermission(
                    treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException e) {
            // The picker does not always offer a persistable grant; the copy works either way.
            Log.w(TAG, "No persistable permission for " + treeUri + ": " + e.getMessage());
        }
        return true;
    }

    static String describe(List<String> missing) {
        return Arrays.toString(missing.toArray());
    }
}
