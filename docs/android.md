# Android build of Tron 2.0

The Android app runs the same engine, Tron client and game modules as the desktop builds, as native
code of the phone. The engine is `libmain.so`: `SDLActivity` loads it, and its `main()` starts the
client (SDL renames `main` on Android). The Direct3D 9 renderer draws through the in-tree Direct3D 9
subset on OpenGL ES 3.0 (`platform/gles`), which runs on the GL ES context of the SDL window.
OpenAL Soft plays the sound through OpenSL ES, and mpg123 the music.

The phone has no keyboard and no mouse, so `platform/android/engine/android_touch.cpp` draws an
overlay of zones that press keys and turn the view. See [Touch controls](#touch-controls).

## Requirements

- Android SDK with the platform of API 34, and Android NDK `26.3.11579264` (r26d, the version in
  `platform/android/app/build.gradle`; `ANDROID_NDK_VERSION` changes it). The app runs on Android 5.0
  (API 21) and later: NDK r26 is the first LTS line without KitKat, and r26d is the current one.
- JDK 17. Gradle 8.2.1 comes with the project: `platform/android/gradlew` is a shell script that
  downloads the distribution on the first run, so no wrapper jar is in the repository.
- Node.js: the build generates the Direct3D 9 base classes of the subset (`platform/gles/gen-d3d9-unsupported.mjs`),
  the string table of `CRes`, and the launcher icon from the icon in the retail `Tron.exe`.
- The retail Tron 2.0 data for a package you can play. The build never copies it into the repository.

`ANDROID_SDK_ROOT` (or `ANDROID_HOME`) tells CMake where the SDK is. The CMake run downloads pinned
files and checks their SHA-256 (`platform/android/cmake/android-deps.cmake`):

- the Direct3D 9 headers of dxvk-native `native-1.9.2b` (headers only: the device is the GL ES shim);
- SDL2 2.32.10, built from source for the ABI as a shared library;
- OpenAL Soft 1.25.2 and mpg123 1.33.7, built from source and linked statically into `libmain.so`.

Each is built once per ABI into `platform/android/app/.deps/<abi>` (set `ANDROID_DEPS_DIR` to move
them), so a clean of the CMake trees does not build them again.

## Build

```sh
platform/android/build.sh
```

The script runs the native build, stages the data and the native libraries, and packages the APK. It
reads the retail data from `/game`; set `TRON_GAME_DIR` to the folder of your copy.

| Variable | Effect |
|---|---|
| `TRON_GAME_DIR` | The retail folder (default `/game`). Its `*.rez`, `Movies/`, `autoexec.cfg` and `Profiles/` go into the package. Optional: without the data the package starts into the launcher, which copies the folder that the player picks on the phone. |
| `TRON_ANDROID_ABI` | The ABI (default `arm64-v8a`). A release can cut the list with `-PabiFilters`. |
| `TRON_ANDROID_VERSION` | The version of the package (default: the short git commit). |
| `TRON_NO_RETAIL=1` | A package with the engine and the modules only, for a test of the build. It starts into the launcher, which then asks for the data on the phone. |
| `ANDROID_DEPS_DIR` | Where the dependencies are built (default `platform/android/app/.deps`). |

Other arguments: `--no-native` packages the last native build, `--install` also installs the APK on
the device of `adb`, `clean` removes the build folders.

Under the hood, gradle builds the native part through CMake:
`platform/android/app/build.gradle` points at the top-level `CMakeLists.txt` of the repository, whose
`ANDROID` branch takes the platform code. The Android build uses one build description with the
desktop builds; there is no second copy of the source list.

## The data on the phone

The build does not need the retail data. A package without it holds the engine and the modules, and
the icon opens `LauncherActivity`, which asks for the folder of Tron 2.0 with the document picker of
the system (`ACTION_OPEN_DOCUMENT_TREE`: no storage permission, any folder, an SD card or a cloud
drive). The whole folder is copied into the internal folder of the app with a progress line, the
archives are checked, and the game starts. A package that was built with `TRON_GAME_DIR` carries the
data and the launcher confirms it in a second, then starts the game.

`GameData.java` holds what both activities use: the names of the files that the client opens, the copy
of a picked tree and of the assets, and the rename that a folder of Windows needs: `Engine.REZ` becomes
`engine.rez`, because the engine asks for that spelling and a phone is case sensitive.

Without a folder picker (a device with no document provider) the files can be pushed with a cable into
the folder of the app:

```sh
adb push /path/to/Tron2.0/. /data/local/tmp/tron
adb shell run-as org.tron2.android cp -r /data/local/tmp/tron/. files/
```

## When the game does not start

A native fault ends the process, and the process holds the launcher too: the window goes away with no
message. The engine writes its output into `tron-log.txt` in the app folder (the Java layer cannot read
logcat), and its crash handler, which is on by default on Android, appends the signal, the faulting
address, the library and the frames. The launcher opens with the fault of the last run when there is
one, and **Share log** writes one file with the device, the state of the data, the top level of the
folder and both engine logs, and opens the share sheet.

The file is also written to the cache folder of the app, and the same text is in logcat under the tags
`Tron2` (the Java layer) and `Lithtech` (the engine). With a cable:

```sh
adb shell run-as org.tron2.android cat files/tron-log.txt
adb logcat -s Tron2 Lithtech
```

The staging step matters. The engine, the game modules and SDL2 have to sit in the native library
folder of the package: Android refuses to `dlopen` a library from anywhere else, and only by a name
without a path. `build.sh` copies them to `platform/android/app/src/main/jniLibs/<abi>`, the folder
that the packager takes as the native libraries:

| File | What it is |
|---|---|
| `libSDL2.so` | The activity's library. `SDLActivity` loads it before the engine, and the engine links it. |
| `libmain.so` | The engine. `SDLActivity` loads it and calls the `SDL_main` in it. |
| `libCShell.so` | The client shell. The engine loads it at start. |
| `libCRes.so` | The resources of the client (the string table of the menus). |
| `libObject.so` | The game code: the objects, the AI and the weapons. |
| `libClientFx.so` | The ClientFX effects of the game code. |

The modules are named after the Windows modules of retail Tron (`CShell.dll`, `CRes.dll`,
`Object.lto`, `ClientFx.fxd`), with the extension of a shared object, because Android accepts no other.
On the desktop the port keeps `.lto` and `.fxd`; on Android those suffixes would keep the files out
of the native library folder, so `game/server/CMakeLists.txt` and `game/clientfx/CMakeLists.txt`
name them `.so` there.

The modules leave the symbols of the engine undefined at link time: `libmain.so`, which Android loads
them from, has them. bionic and the NDK's linker reject that by default, as the Mach-O linker did on
macOS, so the top-level `CMakeLists.txt` adds `-Wl,--allow-shlib-undefined` to the shared libraries of
the Android build. A module that cannot get a symbol shows it at the first start of the game, in the
log of the phone.

## Install and run

```sh
platform/android/build.sh --install
```

Or install by hand: `adb install -r platform/android/app/build/outputs/apk/debug/app-debug.apk`.

On the first start, `TronActivity` copies the data out of `assets/` into the internal files folder of
the app, and drops the marker `.assets-staged` there. That folder is the working folder of the engine:
the game opens its files by relative name, so `engine.rez` has to be in the current folder. The copy
runs once; delete the app's data, or uninstall the app, to stage the data again.

- The archives go into the package in the lower case names that the client opens (`engine.rez`,
  `game.rez`, `game2.rez`, `sound.rez`), with the retail patches `GameDLL.rez` and later untouched:
  the string table of the dialogue is in `GameDLL.rez`.
- `Movies/` goes in whole. The Android build has no FFmpeg, so the game logs the missing decoder and
  the startup movies are skipped. See [Movies](#movies).
- The cache of the files that a server sends is `cache/` in the same folder, which the system may
  clear at any time: it only holds files that the server sends again.

The log goes to logcat under the tag `Lithtech`:

```sh
adb logcat -s Lithtech:V SDL:V
```

## The display

An Android app has one window, made by the activity, and SDL refuses a second one. The engine does not
make the window and never destroys it: `r_InitRender` keeps the one of the activity, with the flags
`SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP`. The picture is the screen; a render-mode change
keeps the window and the GL context, and the shim draws the new back buffer scaled into it.

`ScreenWidth` and `ScreenHeight` therefore change the resolution of the picture inside the window, not
the window. The display menu of retail picks no mode on a phone: the render mode is the size of the
display, and the engine logs it at start. A smaller resolution is a way to make the game faster on a
slower phone.

The activity is `sensorLandscape`, so the game turns with the phone and stays in landscape. The theme
is `NoTitleBar.Fullscreen`: the game draws every pixel.

## Touch controls

The game binds commands to keys and to the mouse (`InputSDL2.cpp`), and the engine reads them with
`SDL_PollEvent` in `CClientMgr::Update`. The touch overlay needs no hook in the game: an SDL event
watch records the key and mouse events that the zones stand for, and `lt_android_touch_pump()`, called
at the top of `CClientMgr::Update` before it polls, pushes them into the queue. The client handles them
as it handles a keyboard and a mouse. The watch never consumes an event, so a menu still gets the
touch.

SDL turns every finger into a mouse by itself: an absolute position, and the left button down on the
press and up on the release. The game reads the left button as fire, so a tap anywhere would shoot,
the absolute position is no use to a view that turns on relative motion, and both would fight with the
events of the zones. The overlay turns that emulation off (`SDL_HINT_TOUCH_MOUSE_EVENTS`) and makes the
mouse that each part of the game needs:

| The game shows | The whole screen is |
|---|---|
| a menu (the game asked the engine for a cursor: `CM_Hardware` in `CursorMgr.cpp`) | a mouse. A press is a click at the position of the finger. |
| the game (`CM_None`: the cursor is off) | the mouse of the view. The zones press the keys, and a finger outside the zones turns. |

The zones, in fractions of the window, so that the letterbox bars do not matter to a thumb:

| Zone | Key or button | Left | Top | Right | Bottom |
|---|---|---|---|---|---|
| Forward | `W` | 0.00 | 0.40 | 0.15 | 0.70 |
| Back | `S` | 0.00 | 0.70 | 0.15 | 1.00 |
| Left | `A` | 0.15 | 0.70 | 0.30 | 1.00 |
| Right | `D` | 0.15 | 0.40 | 0.30 | 0.70 |
| Fire | left mouse button (`Button 0`) | 0.78 | 0.55 | 1.00 | 0.78 |
| Jump | `Space` | 0.78 | 0.78 | 1.00 | 1.00 |
| Use | `E` | 0.56 | 0.78 | 0.78 | 1.00 |
| Reload | `R` | 0.56 | 0.55 | 0.78 | 0.78 |

The left thumb holds the four movement zones of the lower left corner, the right thumb the four actions
of the lower right. A finger anywhere else turns the view: the motion of the finger, in pixels of the
screen, is the relative motion of the mouse, so a gesture turns the view by the same amount on every
phone. A finger that starts on a zone keeps it until the release, so a thumb can slide a little.

The binds come from the retail controls, and the game reads the left mouse button as `Button 0`, which
the retail profile binds to fire. Change the zone table in `android_touch.cpp` to change the layout.

## Sound

OpenAL Soft plays the sound through OpenSL ES, and mpg123 the music, as on the Linux build. Both are
static libraries in `libmain.so`, so the package holds no other native library for them. The audio
session is the one of the app, so the system stops the sound with the activity, as it stops the game.

## Movies

The Android build has no FFmpeg, so the startup movies do not play: the game logs the missing decoder
and goes to the main menu, as it does when a movie file is missing. `Movies/` can stay out of the
package to save space; `build.sh` copies it when the retail folder has it.

## Trade-offs

- **The launch time of a cold start.** The first start copies the retail data out of the package into
  the internal folder of the app, which takes a while for a folder of a few gigabytes. A later start
  opens the copy in place and takes as long as a desktop start.
- **No multiplayer.** The server directory needs the WON/Titan socket layer, as on macOS: the build
  links a stub (`engine/libs/ServerDir/stub`) whose factory returns NULL, so the game has the single
  player levels and the instant action of the disc.
- **No FFmpeg.** The startup movies need the Bink decoder of FFmpeg (`docker/linux/ffmpeg-bink.sh`),
  which the Android build does not build. A package with the decoder is possible: the libraries would
  go into `jniLibs` next to the engine.
- **One window, no window mode.** The game fills the screen; there is no window and no fullscreen
  toggle, because an Android app has neither.
- **The keyboard.** `InputSDL2.cpp` reads a hardware keyboard and an IME as it reads the one of the
  desktop, so the console and the edit boxes of the menus take text. Nothing of the port needs it.

## Troubleshooting

| What happens | What it means |
|---|---|
| The app stops after the first frame, the log has `cannot locate symbol` | A module could not get a symbol of the engine. The build links the modules with unresolved symbols on purpose; the log names the one that is missing. |
| `No retail data in /game (engine.rez)` | `TRON_GAME_DIR` points at no copy of the game. Set it, or use `TRON_NO_RETAIL=1`. |
| The game stops at the loading screen | `engine.rez` is not in the working folder. Check the staged files: `adb shell run-as org.tron2.android ls files`. |
| No sound | The audio session of the app is taken. `adb logcat -s Lithtech:V` logs the backend that OpenAL chose. |
| The picture is slow | Lower the resolution with `+ScreenWidth 1280 +ScreenHeight 720`, or set the option of the performance menu. |
| A touch does nothing in a menu | The menu has no cursor: the press is a click at the position of the finger, and the buttons of retail Tron are at fixed positions of the screen. |

## Continuous integration

`.github/workflows/build.yml` has an `android` job next to the Linux, macOS and browser ones. It
installs the SDK, the build tools, NDK r26d and JDK 17, caches the dependencies that
`platform/android/cmake/android-deps.cmake` builds (keyed by that file), then runs the same release
step as the other platforms with `RELEASE_TARGETS=android-arm64` and `TRON_NO_RETAIL=1`. The artifact
is `dist/tron2-<version>-android-arm64.apk`, and the retail and path checks read it as the zip that it
is, so a release APK can never carry the game data.

Three things of the job are not obvious, and each of them breaks the build when it is left out:

- **ccache has to be installed.** The workflow exports `CMAKE_<LANG>_COMPILER_LAUNCHER=ccache` for
  every job, and CMake fails the configure of a nested project when the launcher does not exist. The
  nested builds of SDL2 and OpenAL Soft therefore run with the launcher unset
  (`cmake -E env --unset=...`), and the job installs ccache for the main build.
- **The licences are accepted by the job, not by `setup-android`.** The action answers a fixed number
  of `sdkmanager --licenses` prompts, and cmdline-tools 16 asks more than that; the job runs
  `yes | sdkmanager --licenses` and names its packages itself.
- **The CMake version is exact.** AGP installs the package `cmake;<version>`, so `3.22.1` works and a
  range such as `3.22.1+` names a package that does not exist.
- **The third-party versions follow that CMake.** AGP hands the tree CMake 3.22.1, and OpenAL Soft
  1.25 links the fmt object library of its static build through a generator expression that arrived in
  CMake 3.26. The dependency is 1.24.1 for that reason, which asks for 3.13 and C++17 and builds with
  the same flags; raising it again raises the CMake of the SDK first.
- **Configure strings are not shell.** `--host=$(uname -m)-linux-android` reached the configure of
  mpg123 as it stands, the shell of the configure split it into several words and `config.sub` stopped
  with "too many arguments". The triplet follows the ABI, and `CC` is the `<triplet><api>-clang`
  wrapper of the NDK, because the bare `clang` of the toolchain file compiles for the host of the
  runner. `--with-cpu` takes a decoder pack of mpg123 (`aarch64`, `arm_fpu`), not a name of the NDK.
- **The makefile of mpg123 needs make.** `CMAKE_MAKE_PROGRAM` is the generator of the configure, and
  gradle runs ninja, which takes no bare `-j` and knows no `install` target of a makefile. The steps
  look up `make` themselves.

A failure of the job reports itself on the check: the step that runs `make-release.sh` captures the log
and publishes the tail of every dependency log, the gradle log and the reason as annotations, so a red
run can be read through `gh api .../check-runs/<job>/annotations` without the job log, which the
sandbox cannot reach. Two of the runs of this branch ended in a 429 of Maven Central and one in an
`apt-get update` of the image that answered 100; the tool step now installs only what the image lacks
and retries, and a download failure of gradle stays a matter of the network.
