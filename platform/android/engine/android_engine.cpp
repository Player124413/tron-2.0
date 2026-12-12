// The folders of the engine on Android.
//
// SDLActivity.java loads libmain.so, calls the SDL_main() in it, and that thread pumps the events.
// The engine's own main() is the Linux one in the kernel (SDL renames it SDL_main on Android); this
// file supplies what a desktop process gets from the command line and from the file system: a
// working folder with the data of the game, and a writable cache folder.
//
// The game reads its files with relative names, and the retail code caches the files that a server
// sends in "c:\de_cache". On Android the APK holds the data read only, so TronActivity.java copies
// the assets into the internal files folder of the app on the first start, and the engine starts
// there. The cache is the cache folder of the app, which the system may clear at any time: it only
// holds files that the server sends again.

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <SDL.h>

#if defined(__ANDROID__)
#include <android/log.h>
#include <SDL_system.h>
#else
// The constants of <android/log.h>, for a build of this file outside the NDK (a syntax check).
#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_WARN 5
#define ANDROID_LOG_ERROR 6
#endif

// platform/android/engine/android_touch.cpp: the touch zones, which press keys and turn the view.
extern "C" void lt_android_touch_init();

// The cache folder, for client_filemgr.cpp. Null until lt_android_engine_startup() runs.
const char *g_pszAndroidCacheDir = nullptr;

// The file that holds the output of the engine, for the launcher to send. The engine writes to stdout
// and stderr, and on a phone those go to logcat, which an app cannot read back without a permission
// that no store grants. Both descriptors point at this file instead, so the last line of a run that
// ended in a native fault is still there on the next start.
const char *g_pszAndroidLogFile = nullptr;

// Set when the redirect of the first statement of main() worked: the later startup must not open the
// file a second time and start the log with a second banner.
static bool g_bLogReady = false;

static void LTAndroidLog(int nPriority, const char *pMessage)
{
#if defined(__ANDROID__)
    __android_log_print(nPriority, "Lithtech", "%s", pMessage);
#else
    fprintf(stderr, "Lithtech: %s\n", pMessage);
#endif
}


static void LTAndroidRedirectOutput(const char *pDataFolder)
{
    // A crash leaves the file large and the interesting part is its end: keep one previous copy.
    char acOld[600];
    snprintf(acOld, sizeof(acOld), "%s/tron-log.old.txt", pDataFolder);
    char acNew[600];
    snprintf(acNew, sizeof(acNew), "%s/tron-log.txt", pDataFolder);

    struct stat st = {};
    if (stat(acNew, &st) == 0 && st.st_size > 8 * 1024 * 1024)
    {
        unlink(acOld);
        rename(acNew, acOld);
    }

    int fd = open(acNew, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd < 0)
    {
        char acMessage[600];
        snprintf(acMessage, sizeof(acMessage), "Cannot open %s: %s", acNew, strerror(errno));
        LTAndroidLog(ANDROID_LOG_WARN, acMessage);
        return;
    }
    // The engine writes with printf, and its crash handler with write() on 2. Both land here.
    fflush(stdout);
    fflush(stderr);
    dup2(fd, STDOUT_FILENO);
    dup2(fd, STDERR_FILENO);
    if (fd > STDERR_FILENO)
    {
        close(fd);
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);

    char acMessage[600];
    snprintf(acMessage, sizeof(acMessage), "Output of the engine: %s", acNew);
    LTAndroidLog(ANDROID_LOG_INFO, acMessage);
    g_bLogReady = true;

}

// Written after the redirect, so the first line of the file marks the run even when the engine dies
// before it prints anything of its own.
static void LTAndroidBanner()
{
    struct stat st = {};
    fputs("\n=== Tron 2.0 on Android: the engine starts ===\n", stderr);
    fflush(stderr);
    (void)st;
}

// Owns the string: a File object in Java, and a static buffer under the test builds.
static char g_acCacheDir[512];
static char g_acLogFile[600];

// The Java side of SDL gives the folder of the File objects of the app. It is inside the APK data
// folder and writable, unlike the APK itself.
static const char *LTAndroidDataDir()
{
#if defined(__ANDROID__)
    return SDL_AndroidGetInternalStoragePath();
#else
    return nullptr;
#endif
}

// Called as the very first thing of main(), before SDL_Init: SDL can fail there, and a run that dies
// inside SDL_Init writes nothing at all when the descriptors still point at logcat. The folder is the
// one that SDL hands out, and SDL_AndroidGetInternalStoragePath works before SDL_Init.
extern "C" void lt_android_early_log()
{
#if defined(__ANDROID__)
    const char *pData = SDL_AndroidGetInternalStoragePath();
    if (pData && pData[0])
    {
        LTAndroidRedirectOutput(pData);
        LTAndroidBanner();
    }
    else
    {
        // The JNI of SDL was not ready after all: the startup opens the file once it knows the folder.
        LTAndroidLog(ANDROID_LOG_WARN, "No folder yet for the log: the engine startup will open it");
    }
#endif
}

extern "C" void lt_android_engine_startup()
{
    const char *pData = LTAndroidDataDir();
    if (pData && pData[0])
    {
        if (chdir(pData) != 0)
        {
            char acMessage[512];
            snprintf(acMessage, sizeof(acMessage), "Cannot start in the data folder %s: %s", pData, strerror(errno));
            LTAndroidLog(ANDROID_LOG_ERROR, acMessage);
        }
    }
    else
    {
        LTAndroidLog(ANDROID_LOG_ERROR, "SDL gave no data folder: the engine starts where the process did");
    }

    // The log: the early attempt of main() uses the folder that SDL hands out, and this is the one that
    // runs for certain, after chdir. When both run, the second one only appends.
    if (!g_bLogReady)
    {
        char acHere[512];
        if (getcwd(acHere, sizeof(acHere)))
        {
            LTAndroidRedirectOutput(acHere);
            LTAndroidBanner();
        }
    }

    // The cache folder: an inner folder of the data folder, so it goes away with the app.
    char acCwd[512];
    if (getcwd(acCwd, sizeof(acCwd)))
    {
        snprintf(g_acCacheDir, sizeof(g_acCacheDir), "%s/cache", acCwd);
        if (mkdir(g_acCacheDir, 0700) != 0 && errno != EEXIST)
        {
            char acMessage[600];
            snprintf(acMessage, sizeof(acMessage), "Cannot make the cache folder %s: %s", g_acCacheDir, strerror(errno));
            LTAndroidLog(ANDROID_LOG_WARN, acMessage);
        }
        g_pszAndroidCacheDir = g_acCacheDir;
        g_pszAndroidLogFile = g_acCacheDir;
        snprintf(g_acLogFile, sizeof(g_acLogFile), "%s/tron-log.txt", acCwd);
        g_pszAndroidLogFile = g_acLogFile;

        char acMessage[600];
        snprintf(acMessage, sizeof(acMessage), "Engine files: %s, cache: %s", acCwd, g_acCacheDir);
        LTAndroidLog(ANDROID_LOG_INFO, acMessage);
    }
    else
    {
        LTAndroidLog(ANDROID_LOG_WARN, "No working folder: the engine caches in the current one");
    }

    // The touch zones: a phone has no keyboard, a mouse or a gamepad.
    lt_android_touch_init();
}

#include "display_mode.h"
// Use the actual SDL surface after it exists, otherwise the current display mode.
extern "C" bool lt_android_render_size(SDL_Window *window, int *width, int *height)
{
    int w = 0, h = 0;
    if (window) SDL_GetWindowSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        SDL_DisplayMode mode{};
        if (SDL_GetCurrentDisplayMode(0, &mode) == 0) { w = mode.w; h = mode.h; }
    }
    if (w <= 0 || h <= 0) return false;
    if (!AndroidRenderSize(w, h, *width, *height)) return false;
    fprintf(stderr, "LTDISPLAY: surface=%dx%d render=%dx%d\n", w, h, *width, *height);
    return true;
}
