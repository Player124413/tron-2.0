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

// Owns the string: a File object in Java, and a static buffer under the test builds.
static char g_acCacheDir[512];

static void LTAndroidLog(int nPriority, const char *pMessage)
{
#if defined(__ANDROID__)
    __android_log_print(nPriority, "Lithtech", "%s", pMessage);
#else
    fprintf(stderr, "Lithtech: %s\n", pMessage);
#endif
}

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
