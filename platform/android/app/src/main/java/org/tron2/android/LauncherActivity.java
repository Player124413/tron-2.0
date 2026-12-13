package org.tron2.android;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import android.text.util.Linkify;
import android.text.method.LinkMovementMethod;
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

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONObject;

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
    private static final String ABOUT_NOTICE_VERSION = "2";
    private static final String RELEASE_API = "https://api.github.com/repos/Player124413/tron-2.0/releases/latest";
    private static final long UPDATE_CHECK_INTERVAL_MS = 12L * 60L * 60L * 1000L;
    private static final int REQUEST_TREE = 1;
    private static final int REQUEST_INSTALL_PERMISSION = 2;
    private static final int MAX_APK_BYTES = 1024 * 1024 * 1024;
    private static final String UPDATE_APK = "tron2-update.apk";

    private TextView mStatus;
    private TextView mDetail;
    private ProgressBar mProgress;
    private Button mPick;
    private Button mStart;
    private Button mShare;
    private Button mTouch;
    private Button mUpdates;
    private boolean mCheckingUpdates;
    private final Handler mUi = new Handler(Looper.getMainLooper());
    private final ExecutorService mNetwork = Executors.newSingleThreadExecutor();

    private boolean russian() {
        String lang=getSharedPreferences("launcher", MODE_PRIVATE).getString("language","auto");
        return lang.equals("ru") || (lang.equals("auto") && Locale.getDefault().getLanguage().equals("ru"));
    }
    private String tr(String english,String russian) { return russian() ? russian : english; }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();
        refresh();
        if (!ABOUT_NOTICE_VERSION.equals(getSharedPreferences("launcher", MODE_PRIVATE)
                .getString("about_notice_version", ""))) {
            mUi.postDelayed(this::showAboutDialog, 400);
        } else {
            mUi.postDelayed(() -> checkForUpdates(false), 700);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        updateTouchButton();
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
        subtitle.setText(tr("Point the game at the folder of Tron 2.0 on this device. The files are copied into the app, once.",
                "Выберите папку с игрой Tron 2.0 на устройстве. Файлы будут скопированы в приложение один раз."));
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
        mPick.setText(tr("Choose the folder of Tron 2.0", "Выбрать папку Tron 2.0"));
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
                    setStatus(tr("This device has no folder picker", "На устройстве нет выбора папки"), tr("Install a file manager, or copy the game with 'adb push' into ", "Установите файловый менеджер или скопируйте игру через adb push в ") + GameData.folder(LauncherActivity.this));
                }
            }
        });
        root.addView(mPick, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        // Some vendor themes render a Switch without a visible track. A full-width
        // button keeps both the current state and the action readable on every theme.
        mTouch = new Button(this);
        updateTouchButton();
        mTouch.setOnClickListener(v -> {
            TouchConfig config = new TouchConfig(this);
            config.setEnabled(!config.enabled());
            updateTouchButton();
        });
        root.addView(mTouch, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        mStart = new Button(this);
        mStart.setText(tr("Start the game", "Начать игру"));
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
        mShare.setText(tr("Share log", "Отправить отчёт"));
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

        Button edit=new Button(this); edit.setText(tr("Edit touch controls", "Настроить кнопки"));
        edit.setOnClickListener(v->startActivity(new Intent(this,TouchEditorActivity.class))); root.addView(edit);
        Button lang=new Button(this); lang.setText(tr("Language: English / Русский", "Язык: Русский / English"));
        lang.setOnClickListener(v->{ getSharedPreferences("launcher",MODE_PRIVATE).edit().putString("language",russian()?"en":"ru").apply(); recreate(); });
        root.addView(lang);
        Button about = new Button(this);
        about.setText(tr("About this port", "Об этом порте"));
        about.setOnClickListener(v -> showAboutDialog());
        root.addView(about);
        mUpdates = new Button(this);
        mUpdates.setText(tr("Check for updates", "Проверить обновления"));
        mUpdates.setOnClickListener(v -> checkForUpdates(true));
        root.addView(mUpdates);
        TextView guide=new TextView(this); guide.setTextColor(Color.LTGRAY);
        guide.setText(tr("Tap the ••• button in game for choices and extra actions. Tap videos to skip. Drag, resize or hide buttons in the editor.",
            "Нажмите ••• в игре для выбора ответов и дополнительных действий. Видео пропускается нажатием. Настраивайте кнопки в редакторе."));
        root.addView(guide);
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.rgb(12, 16, 24));
        scroll.addView(root);
        setContentView(scroll);
    }

    private void showAboutDialog() {
        if (isFinishing()) return;
        String credits = tr(
                "Android port by Player1444.\nTelegram: https://t.me/player1444ports\n\nThis Android port would not exist without the original Tron 2.0 project. Thank you, Mheaus and everyone who contributed:\nhttps://github.com/Mheaus/tron-2.0",
                "Android-порт: Player1444.\nTelegram: https://t.me/player1444ports\n\nБез исходного проекта Tron 2.0 этого Android-порта не существовало бы. Спасибо Mheaus и всем участникам проекта:\nhttps://github.com/Mheaus/tron-2.0");
        AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle(tr("About the port", "Об Android-порте"))
                .setMessage(credits)
                .setPositiveButton(tr("Continue", "Продолжить"), null)
                .create();
        dialog.setOnShowListener(d -> {
            TextView message = dialog.findViewById(android.R.id.message);
            if (message != null) {
                Linkify.addLinks(message, Linkify.WEB_URLS);
                message.setMovementMethod(LinkMovementMethod.getInstance());
            }
        });
        dialog.setOnDismissListener(d -> {
            getSharedPreferences("launcher", MODE_PRIVATE).edit()
                    .putString("about_notice_version", ABOUT_NOTICE_VERSION).apply();
            checkForUpdates(false);
        });
        dialog.show();
    }

    private static final class ReleaseUpdate {
        String tag;
        String notes;
        String apkUrl;
        String apkName;
        String digest;
    }

    private int releaseVersionCode(String tag) {
        java.util.regex.Matcher m = java.util.regex.Pattern
                .compile("^v?(\\d+)\\.(\\d+)\\.(\\d+)(?:[-+].*)?$")
                .matcher(tag == null ? "" : tag);
        if (!m.matches()) return 1;
        try {
            long code = Long.parseLong(m.group(1)) * 1000000L
                    + Long.parseLong(m.group(2)) * 1000L + Long.parseLong(m.group(3));
            return code > 0 && code <= Integer.MAX_VALUE ? (int) code : 1;
        } catch (NumberFormatException e) {
            return 1;
        }
    }

    private int installedVersionCode() {
        try {
            PackageInfo info = getPackageManager().getPackageInfo(getPackageName(), 0);
            return Build.VERSION.SDK_INT >= 28 ? (int) info.getLongVersionCode() : info.versionCode;
        } catch (Exception e) {
            return 1;
        }
    }

    private void checkForUpdates(boolean userInitiated) {
        if (mCheckingUpdates || isFinishing()) return;
        long now = System.currentTimeMillis();
        long previous = getSharedPreferences("launcher", MODE_PRIVATE).getLong("last_update_check", 0);
        if (!userInitiated && now - previous < UPDATE_CHECK_INTERVAL_MS) return;
        mCheckingUpdates = true;
        if (userInitiated && mUpdates != null) {
            mUpdates.setEnabled(false);
            mUpdates.setText(tr("Checking…", "Проверяем…"));
        }
        mNetwork.execute(() -> {
            ReleaseUpdate update = null;
            Exception failure = null;
            try {
                HttpURLConnection connection = (HttpURLConnection) new URL(RELEASE_API).openConnection();
                connection.setRequestMethod("GET");
                connection.setConnectTimeout(12000);
                connection.setReadTimeout(12000);
                connection.setRequestProperty("Accept", "application/vnd.github+json");
                connection.setRequestProperty("User-Agent", "Tron2-Android-UpdateChecker");
                int status = connection.getResponseCode();
                if (status == HttpURLConnection.HTTP_OK) {
                    StringBuilder json = new StringBuilder();
                    try (InputStream in = new BufferedInputStream(connection.getInputStream())) {
                        byte[] buffer = new byte[4096];
                        int n;
                        while ((n = in.read(buffer)) != -1) json.append(new String(buffer, 0, n, "UTF-8"));
                    }
                    JSONObject release = new JSONObject(json.toString());
                    String tag = release.optString("tag_name", "");
                    if (releaseVersionCode(tag) > installedVersionCode()) {
                        ReleaseUpdate found = new ReleaseUpdate();
                        found.tag = tag;
                        found.notes = release.optString("body", "").trim();
                        JSONArray assets = release.optJSONArray("assets");
                        if (assets != null) {
                            for (int i = 0; i < assets.length(); i++) {
                                JSONObject asset = assets.optJSONObject(i);
                                if (asset == null) continue;
                                String name = asset.optString("name", "");
                                if (name.toLowerCase(Locale.ROOT).endsWith(".apk")
                                        && name.toLowerCase(Locale.ROOT).contains("universal")) {
                                    found.apkName = name;
                                    found.apkUrl = asset.optString("browser_download_url", "");
                                    found.digest = asset.optString("digest", "");
                                    break;
                                }
                            }
                        }
                        update = found;
                    }
                } else if (status != HttpURLConnection.HTTP_NOT_FOUND) {
                    throw new IOException("GitHub API returned HTTP " + status);
                }
                connection.disconnect();
            } catch (Exception e) {
                failure = e;
                Log.w(TAG, "Update check failed", e);
            }
            getSharedPreferences("launcher", MODE_PRIVATE).edit().putLong("last_update_check", now).apply();
            final ReleaseUpdate available = update;
            final Exception error = failure;
            mUi.post(() -> {
                mCheckingUpdates = false;
                if (mUpdates != null) {
                    mUpdates.setEnabled(true);
                    mUpdates.setText(tr("Check for updates", "Проверить обновления"));
                }
                if (available != null) {
                    String deferred = getSharedPreferences("launcher", MODE_PRIVATE).getString("deferred_update", "");
                    if (userInitiated || !available.tag.equals(deferred)) showUpdateDialog(available);
                } else if (userInitiated) {
                    setStatus(error == null ? tr("No newer release found", "Новой версии пока нет")
                            : tr("Could not check for updates", "Не удалось проверить обновления"),
                            error == null ? tr("Check GitHub Releases again later.", "Попробуйте проверить GitHub Releases позже.") : error.getMessage());
                }
            });
        });
    }

    private String plainReleaseNotes(String markdown) {
        return markdown.replaceAll("(?m)^#{1,6}\\s*", "")
                .replaceAll("(?m)^\\s*[-*]\\s+", "• ")
                .replaceAll("\\[([^]]+)\\]\\((https?://[^)]+)\\)", "$1 ($2)")
                .replace("**", "").replace("`", "");
    }

    private void showUpdateDialog(ReleaseUpdate update) {
        if (isFinishing()) return;
        String notes = update.notes.isEmpty() ? tr("No release notes were provided.", "Описание изменений не указано.") : plainReleaseNotes(update.notes);
        if (update.apkUrl.isEmpty()) notes += tr("\n\nThis release has no universal Android APK yet.", "\n\nВ этом релизе пока нет универсального APK для Android.");
        ScrollView scroll = new ScrollView(this);
        TextView text = new TextView(this);
        text.setText(notes);
        text.setTextColor(Color.rgb(35, 42, 52));
        text.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        text.setPadding(dp(20), dp(12), dp(20), dp(12));
        scroll.addView(text);
        AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle(tr("Update available: ", "Доступно обновление: ") + update.tag)
                .setView(scroll)
                .setPositiveButton(tr("Download now", "Скачать сейчас"), (d, which) -> {
                    if (!update.apkUrl.isEmpty()) {
                        getSharedPreferences("launcher", MODE_PRIVATE).edit().remove("deferred_update").apply();
                        downloadUpdate(update);
                    }
                })
                .setNegativeButton(tr("Later", "Позже"), (d, which) ->
                        getSharedPreferences("launcher", MODE_PRIVATE).edit().putString("deferred_update", update.tag).apply())
                .create();
        dialog.setOnShowListener(d -> dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(!update.apkUrl.isEmpty()));
        dialog.show();
    }

    private void downloadUpdate(ReleaseUpdate update) {
        setStatus(tr("Downloading update…", "Скачиваем обновление…"), update.apkName);
        if (mUpdates != null) mUpdates.setEnabled(false);
        mNetwork.execute(() -> {
            File target = new File(getCacheDir(), UPDATE_APK);
            File partial = new File(getCacheDir(), UPDATE_APK + ".part");
            Exception failure = null;
            try {
                HttpURLConnection connection = (HttpURLConnection) new URL(update.apkUrl).openConnection();
                connection.setInstanceFollowRedirects(true);
                connection.setConnectTimeout(20000);
                connection.setReadTimeout(30000);
                connection.setRequestProperty("User-Agent", "Tron2-Android-Updater");
                if (connection.getResponseCode() != HttpURLConnection.HTTP_OK)
                    throw new IOException("APK download returned HTTP " + connection.getResponseCode());
                int expectedLength = connection.getContentLength();
                if (expectedLength > MAX_APK_BYTES) throw new IOException("APK is larger than 1 GiB");
                MessageDigest sha = MessageDigest.getInstance("SHA-256");
                long total = 0;
                try (InputStream in = new BufferedInputStream(connection.getInputStream());
                     OutputStream out = new FileOutputStream(partial)) {
                    byte[] buffer = new byte[64 * 1024];
                    int n;
                    while ((n = in.read(buffer)) != -1) {
                        total += n;
                        if (total > MAX_APK_BYTES) throw new IOException("APK is larger than 1 GiB");
                        sha.update(buffer, 0, n);
                        out.write(buffer, 0, n);
                    }
                }
                connection.disconnect();
                if (total < 1024) throw new IOException("Downloaded APK is empty or incomplete");
                if (update.digest.startsWith("sha256:")) {
                    String actual = hex(sha.digest());
                    String expected = update.digest.substring("sha256:".length()).toLowerCase(Locale.ROOT);
                    if (!actual.equals(expected)) throw new IOException("APK SHA-256 does not match GitHub release metadata");
                }
                if (target.exists() && !target.delete()) throw new IOException("Cannot replace cached APK");
                if (!partial.renameTo(target)) throw new IOException("Cannot finalize downloaded APK");
            } catch (Exception e) {
                failure = e;
                partial.delete();
            }
            final Exception error = failure;
            mUi.post(() -> {
                if (mUpdates != null) mUpdates.setEnabled(true);
                if (error != null) {
                    setStatus(tr("Update download failed", "Не удалось скачать обновление"), error.getMessage());
                    return;
                }
                getSharedPreferences("launcher", MODE_PRIVATE).edit().putString("pending_apk", target.getAbsolutePath()).apply();
                tryInstallDeferredApk();
            });
        });
    }

    private static String hex(byte[] bytes) {
        StringBuilder out = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) out.append(String.format(Locale.ROOT, "%02x", b & 0xff));
        return out.toString();
    }

    private void tryInstallDeferredApk() {
        String path = getSharedPreferences("launcher", MODE_PRIVATE).getString("pending_apk", null);
        if (path == null) return;
        File apk = new File(path);
        if (!apk.isFile()) {
            getSharedPreferences("launcher", MODE_PRIVATE).edit().remove("pending_apk").apply();
            return;
        }
        if (Build.VERSION.SDK_INT >= 26 && !getPackageManager().canRequestPackageInstalls()) {
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:" + getPackageName())), REQUEST_INSTALL_PERMISSION);
            } catch (Exception e) {
                setStatus(tr("Allow installs from this app to update", "Разрешите этому приложению устанавливать обновления"), e.getMessage());
            }
            return;
        }
        getSharedPreferences("launcher", MODE_PRIVATE).edit().remove("pending_apk").apply();
        try {
            Uri uri = TronLogProvider.uriFor(apk.getName());
            Intent install = new Intent(Intent.ACTION_VIEW);
            install.setDataAndType(uri, "application/vnd.android.package-archive");
            install.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivity(install);
        } catch (Exception e) {
            setStatus(tr("Could not open the Android installer", "Не удалось открыть установщик Android"), e.getMessage());
        }
    }

    private void updateTouchButton() {
        if (mTouch == null) return;
        boolean enabled = new TouchConfig(this).enabled();
        mTouch.setText(enabled
                ? tr("Touch controls: ON — tap to turn off", "Сенсорное управление: ВКЛ — нажмите, чтобы отключить")
                : tr("Touch controls: OFF — tap to turn on", "Сенсорное управление: ВЫКЛ — нажмите, чтобы включить"));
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
            setStatus(tr("The game data is ready", "Файлы игры готовы"), dir.toString());
            mPick.setText(tr("Replace the game data", "Заменить файлы игры"));
            mStart.setVisibility(View.VISIBLE);
            mPick.setVisibility(View.VISIBLE);
            return;
        }
        String hint = GameData.hint(missing);
        if (hint != null && russian()) hint = "Нужна версия Tron 2.0 с обновлением 1.042: файлы GameDLL.rez и Gamep*.rez входят в это обновление.";
        setStatus(tr("The game data is missing", "Файлы игры не найдены"), tr("Not found in ", "Не найдено в ") + dir + ": "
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
            setStatus(tr("The last start ended with an error", "Последний запуск завершился ошибкой"), tr("The engine left no message. Send the log: it holds what ran before the end.", "Движок не оставил сообщение. Отправьте отчёт для диагностики."));
        } else {
            // The first line names the fault; the rest is the stack, which belongs in the report and
            // not on a phone screen.
            int end = fault.indexOf('\n');
            String first = end < 0 ? fault : fault.substring(0, end);
            setStatus(tr("The last start ended with an error", "Последний запуск завершился ошибкой"), first
                    + tr("\n\nSend the log using the button below.", "\n\nОтправьте отчёт кнопкой ниже."));
        }
        mShare.setText(tr("Share log (the game crashed)", "Отправить отчёт о сбое"));
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQUEST_INSTALL_PERMISSION) {
            if (Build.VERSION.SDK_INT < 26 || getPackageManager().canRequestPackageInstalls()) {
                tryInstallDeferredApk();
            } else {
                setStatus(tr("Update is ready when you allow installs from this app", "Обновление готово; разрешите установку из этого приложения"),
                        tr("Tap Check for updates and Download now when ready.", "Когда будете готовы, снова проверьте обновления и нажмите «Скачать сейчас»."));
            }
            return;
        }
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
        setStatus(tr("Copying the game", "Копирование игры"), tr("This can take a few minutes: Tron 2.0 is about a gigabyte", "Это может занять несколько минут: размер игры около гигабайта"));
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
                            setStatus(tr("The copy did not finish", "Копирование не завершено"), e.getMessage());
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
            setStatus(tr("Cannot read the log", "Не удалось прочитать отчёт"), e.getMessage());
        } catch (android.content.ActivityNotFoundException e) {
            setStatus(tr("No app to send the log with", "Нет приложения для отправки отчёта"), tr("The log is written to ", "Отчёт сохранён в ") + getCacheDir());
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
