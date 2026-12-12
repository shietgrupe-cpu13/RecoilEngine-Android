# Android Platform Gap Analysis

**Repository:** `shietgrupe-cpu13/RecoilEngine-Android`
**Worktree:** `E:\BAR-SAVANT`, branch `research/android-port-audit`
**Development foundation (agreed):** official upstream `beyond-all-reason/RecoilEngine` master `c0406e7479274274e93872d798e12c84a6dc339c`
**Existing fork baseline (reference only):** `a49a8ecc5265c4dd3f8d0016d90b32e81e22c73b` (Apple Silicon `main`, preserved)
**Target:** Poco X7 Pro (Dimensity 8400-Ultra, Mali-G720, Android 16 / API 36), `arm64-v8a`

> **Evidence labels:** **[verified]** read from source/git in this worktree ·
> **[upstream]** checked against upstream/master `c0406e7479` ·
> **[docs]** from `docs/` · **[hypothesis]** reasoned but unproven ·
> **[device]** requires the actual device/NDK probe.

---

## 1. Core finding: Android is not desktop Linux

Android's toolchain sets `CMAKE_SYSTEM_NAME=Android`, which CMake treats as a
Unix-like system. The engine therefore takes its **Linux** branch in every
platform dispatch. That branch is a desktop-Linux implementation, not a Bionic
implementation. The correct model is a **new `Platform/Android` platform**,
selected explicitly, that reuses only the portable pieces of the Linux code.

**[verified]** `rts/System/CMakeLists.txt:207-236` selects platform sources:
`if (APPLE)` → Mac, `elseif (UNIX)` → Linux, `elseif (WIN32)` → Windows.
On Android `UNIX` is true, so the desktop-Linux set is compiled:

| File (`rts/System/CMakeLists.txt:135-141,164-169`) | Android status |
|---|---|
| `Platform/Linux/WindowManagerHelper.cpp` | **Hard compile failure:** `#include <X11/Xlib.h>` and Xlib calls (`XInternAtom`, `XChangeProperty`, `XGetWindowProperty`). No X11 on Android. |
| `Platform/Linux/MessageBox.cpp` | Compiles, but spawns `zenity`/`kdialog`/`xmessage` → useless on Android. |
| `Platform/Linux/CrashHandler.cpp` | **Hard compile failure:** `#include <execinfo.h>` and `#include <libunwind.h>`, `backtrace*()`/`unw_*()`. |
| `Platform/Linux/Futex.cpp` | `#include <linux/futex.h>`, `syscall(SYS_futex, ...)`. Likely the most portable file, but header/syscall availability is **[device]**/[needs verification] at the pinned NDK. |
| `Platform/Linux/ThreadSupport.cpp` | Mostly Bionic-compatible: pthreads, `syscall(SYS_gettid)`, `/proc/<pid>/task/<tid>/status` self-inspection. |
| `Platform/Linux/CpuTopology.cpp` | Reads `/sys/devices/system/cpu/...`; works in principle but heterogeneous big.LITTLE and SELinux restrictions need an Android-specific classification. |

Additional desktop-Linux assumptions in common sources:

- **[verified]** `rts/System/Platform/Threading.cpp:394` calls
  `pthread_setschedparam(..., SCHED_BATCH, ...)`. `SCHED_BATCH` availability in
  Bionic and whether Android permits it are **[device]**/[needs verification].
- **[verified]** `rts/System/Platform/Misc.cpp:112-121` computes the user dir via
  `getpwuid(getuid())->pw_dir` → `/` on Android. Not writable.
- **[verified]** `rts/System/Platform/SharedLib.cpp` uses `Linux/SoLib.cpp`
  (`dlopen`/`dlsym`) on all non-Windows platforms. `dlopen` works on Android, but
  only system libraries and the APK native library directory are loadable.
- **[verified]** `rts/lib/glad/CMakeLists.txt` adds `glad_glx.c` whenever
  `UNIX AND NOT MINGW AND NOT APPLE` → includes Android. `glad_glx.c` uses GLX,
  which does not exist on Android.
- **[verified]** `rts/Rendering/GL/glxHandler.cpp` is guarded by
  `!HEADLESS && !_WIN32 && !__APPLE__` and includes `<glad/glad_glx.h>`.
  It must additionally exclude Android for GUI builds.
- **[verified]** `rts/CMakeLists.txt:113-119` requires `Libunwind 1.4.0` and
  `lzma` for every `UNIX AND NOT APPLE AND NOT OpenBSD` system, including Android.

---

## 2. Build system and toolchain

**[verified]** Root `CMakeLists.txt`:
- CMake ≥ 3.27 (line 1), C++23 (lines 3-5).
- Architecture gate (lines 111-119) accepts `aarch64` → `IS_ARM64_BUILD`.
- `UNIX AND NOT MINGW` install-path branch applies to Android (line 126).
- `if (APPLE)` bundle handling skipped on Android.
- `find_package(SDL2 MODULE)` (line 317) must resolve an **Android** SDL2.
- `find_package_static(DevIL 1.8.0 REQUIRED)` (line 319) must resolve an
  **Android** DevIL.
- `SPRING_DATADIR` is baked in via `-DSPRING_DATADIR=...` (line 232) on
  `NOT WIN32 AND NOT MACOSX_BUNDLE`, i.e. also Android. It must not be a host path.

Required additions:
1. NDK toolchain invocation: `-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake`,
   `-DANDROID_ABI=arm64-v8a`, `-DANDROID_PLATFORM=android-<minSdk>`,
   `-DANDROID_STL=c++_static` (or `c++_shared` with `libc++_shared.so` packaged).
2. An explicit `ANDROID` branch in root CMake **before** the generic `UNIX`
   branch.
3. `Platform/Android` source set mirroring `Platform/Linux`/`Platform/Mac`.
4. Skipping X11/Xcursor, host Fontconfig/EXPAT/Freetype, and libunwind on Android.
5. Static/shared policy: Android app native code is normally a shared library
   loaded by the Java Activity; a standalone executable only runs from
   `adb shell`/Termux. The headless milestone can be an executable run via
   `adb shell`; the GUI milestone must be a shared library (`libmain.so`) plus APK.

**Minimum SDK:** target Android 16. A practical floor is API 24-26 (SDL2's
Android support is fine there; API 26+ removes several `pthread_setname_np`
guards). Exact floor is an open product decision.

---

## 3. Bionic libc compatibility

| Area | Source | Android status |
|---|---|---|
| pthreads, mutexes, condvars | `rts/System/Platform/Threading.h`, `SpringThreading.h` | Compatible. |
| futex | `Platform/Linux/Futex.cpp` | Kernel futex exists; `linux/futex.h` + `SYS_futex` **[device]**/verify. |
| affinity | `Platform/Threading.cpp:266-311` | `sched_getaffinity`/`sched_setaffinity` exist (API 21+), but **Android restricts the allowed CPU set**: the mask is intersected with the process cpuset; background apps may be confined to a restricted cpuset (often little cores). Requesting cores outside it fails with `EINVAL` or silently yields fewer CPUs. The code already handles failure (returns 0) but must not retry/log in a loop. |
| scheduling policy | `Platform/Threading.cpp:394` | `SCHED_BATCH` may be undefined in Bionic and may be rejected. Apps cannot use real-time policies (`SCHED_FIFO`/`RR`) without `CAP_SYS_NICE`; only nice-level adjustments are allowed. Guard and ignore failure. **[device]** |
| `pthread_setname_np` | `Platform/Threading.cpp:515` | Available on modern Bionic (API 26+). Guard for lower minSdk. |
| `getpwuid`/`getuid` | `Platform/Misc.cpp:119` | Present, but home is `/`. Unusable for data dirs. |
| `realpath`, `pathconf` | `Platform/Misc.cpp:154-218` | Present. |
| `execinfo`/`backtrace` | `Platform/Linux/CrashHandler.cpp:17` | Not a supported NDK app dependency. Replace. |
| `libunwind` | same + `rts/CMakeLists.txt:113` | Not shipped for apps. Replace. |
| `<ucontext.h>` | `Platform/Linux/ThreadSupport.h` | Bionic provides `ucontext.h`, but `getcontext`/`makecontext` availability varies by API. Verify whether the thread-suspend path uses them. **[device]** |
| `dlopen`/`dlsym` | `Platform/Linux/SoLib.cpp` | Works; limited search paths. |
| locale | `Main.cpp` (`setlocale`) | Bionic locale support is limited; engine uses UTF-8 internally. |
| `/proc` self-inspection | `Platform/Linux/ThreadSupport.cpp` | Works for the app's own process. |
| `/sys` CPU topology | `Platform/Linux/CpuTopology.cpp` | Partially readable; some files may be denied. Fall back gracefully. |

**Affinity recommendation [hypothesis, to measure]:** default to no hard
pinning on Android and let the Android EAS scheduler place threads across the
1+3+4 topology. Keep the engine's existing pinning knobs for experiments.

---

## 4. Threading, CPU topology and scheduling

**[verified]** `rts/System/Platform/Linux/CpuTopology.cpp` reads
`/sys/devices/system/cpu/online` (line 36), `topology/thread_siblings_list`
(line 105), cache sizes (lines 199-306), and classifies ARM cores by cache size
(`detect_arm_core_types`, line 335). On Dimensity 8400 the prime A725 and the
three A725 cores may classify identically. This is acceptable for reporting but
argues against aggressive pinning.

Futex-based synchronization (`spring_futex`, `linux_signal`) is used by the
thread pool. If `linux/futex.h` is unavailable at the pinned NDK, the portable
fallback is `std::mutex`/`condition_variable` (behavior-neutral outside synced
sim code, but must be benchmarked).

---

## 5. Signals, crash handling and stack unwinding

**[verified]** `Platform/Linux/CrashHandler.cpp` depends on `execinfo.h`,
`libunwind.h`, `dlfcn.h`, `sys/resource.h`.

Android approach:
- New `Platform/Android/CrashHandler.cpp`.
- Unwinding options: (a) log-only handler writing to logcat + `infolog.txt` and
  re-raising the signal; (b) NDK `<unwind.h>` `_Unwind_Backtrace`; (c) platform
  tombstone (`debuggerd`) via `/data/tombstones` on debuggable builds (root/
  debugger access only). `libunwindstack` is a platform library, not an NDK
  app dependency.
- Remove the libunwind/lzma requirement for Android in `rts/CMakeLists.txt`.
- Remember Android installs its own signal handlers (linker/debuggerd); a custom
  handler must cooperate and re-raise, not swallow crashes.

---

## 6. Filesystem, storage and JNI data directories

**[verified]** `rts/System/FileSystem/DataDirLocater.cpp` on non-Windows adds
`$XDG_CONFIG_HOME/spring`, `~/.spring`, `/etc/spring/datadir`
(lines 319-353), then the binary dir; `SPRING_DATADIR`/`SPRING_WRITEDIR`
env vars are honored (lines 384-435).

On Android there is no `$HOME` and scoped storage forbids arbitrary writes.
The writable roots must come from the Android app context:

| Directory | Typical path | Source |
|---|---|---|
| Internal files | `/data/user/0/<pkg>/files` | `Context.getFilesDir()` / `SDL_AndroidGetInternalStoragePath()` |
| External app files | `/storage/emulated/0/Android/data/<pkg>/files` | `Context.getExternalFilesDir(null)` / `SDL_AndroidGetExternalStoragePath()` |
| Cache | `/data/user/0/<pkg>/cache` | `Context.getCacheDir()` |

**JNI integration:** SDL2's Android Java glue already holds the `Activity` and
`Context`; SDL exposes the internal/external storage paths directly, so no
custom JNI is strictly required if SDL is used. If the engine needs SAF (user-
picked content directories) or MediaStore, a small Java/Kotlin helper that
calls back into native code via JNI is required. Recommendation: use
app-specific external storage for the multi-GB BAR content (no runtime
permission on modern Android) and add SAF only for importing user-supplied
archives.

`pr-downloader` writes through the same VFS paths and must be pointed at the
app data dir. `SPRING_DATADIR` must not be a host path on Android.

---

## 7. Logging and message boxes

**[verified]** `rts/System/Log/ConsoleSink.cpp:43,58` writes to `stdout`; on
Android that is invisible. Add a logcat sink using `__android_log_print` (tag
e.g. `BAR`/`Recoil`) and keep the `infolog.txt` file sink in the app data dir.

**[verified]** `Platform/Linux/MessageBox.cpp` spawns desktop dialogs. Android
should implement `Platform::MsgBox` via `SDL_ShowSimpleMessageBox` (SDL's
Android backend shows a native dialog) or logcat-only in headless builds.

---

## 8. SDL2, lifecycle, JNI and input

**[verified]** The engine creates its window/context through SDL2
(`rts/Rendering/GlobalRendering.cpp:448-548,550-639`), polls events in
`SpringApp.cpp` (~1100-1360), and presents with `SDL_GL_SwapWindow`
(`GlobalRendering.cpp:785`).

Android specifics:
- SDL2 Android requires the Java `SDLActivity` glue and the native entry point
  renamed to `SDL_main` (via `<SDL_main.h>`). The engine defines plain `main()`
  at `rts/System/Main.cpp:83`.
- Activity lifecycle (pause/resume, surface destroy/recreate, audio focus, back
  button, orientation) must be integrated; the engine assumes a persistent
  desktop window.
- `SDL_SysWMinfo` on Android exposes `android.window` (`ANativeWindow*`), the
  handle an EGL surface is created from.
- Input is mouse/keyboard-centric (`MouseInput.cpp`, `aGui/*`,
  `Rml/Backends/RmlUi_SystemInterface.cpp`, `SpringApp.cpp`). SDL synthesizes
  mouse events from touch, but BAR's UI (right-click, drag selection, hover,
  hotkeys) needs a real touch scheme. Product-level gap.
- Audio: OpenAL Soft has AAudio/OpenSL ES backends; SDL audio also works. Focus
  changes need handling.

---

## 9. NDK r28+ and 16 KB page compatibility

- Android 15+ supports devices with **16 KB memory pages**; Google Play requires
  16 KB compatibility for apps targeting Android 15+ from November 2025. Android
  16 continues this. **[vendor/needs verification against the pinned NDK]**
- NDK r27 introduced `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES` (ndk-build) /
  `-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON` (CMake toolchain). NDK r28 is
  expected to default arm64 shared libraries to 16 KB alignment; confirm against
  the exact NDK release notes before pinning. **[device]**
- Requirement: all packaged `.so` files (engine + `libc++_shared.so` if dynamic)
  must be 16 KB-aligned (`-Wl,-z,max-page-size=16384` or the NDK default).
  Verify with `llvm-readelf -lW` (`LOAD` alignment ≥ 0x4000).
- Engine code that assumes 4 KB pages (rare) must be checked; most uses are
  `sysconf(_SC_PAGESIZE)`-based and already portable.

---

## 10. Proposed `Platform/Android` contents

```
rts/System/Platform/Android/
  CpuTopology.cpp        # sysfs read + big.LITTLE classification (reuse Linux logic)
  ThreadSupport.cpp      # pthread wrappers; no /proc dependence beyond self
  Futex.h / Futex.cpp    # or reuse Linux Futex if NDK headers allow
  CrashHandler.cpp       # logcat + unwind.h (or log-only first)
  MessageBox.cpp         # SDL_ShowSimpleMessageBox
  WindowManagerHelper.cpp# no-op / SDL window utilities only
  LogSinkAndroid.cpp     # __android_log_print
  AndroidStorage.cpp     # app data dirs via SDL/Java
  SoLib.cpp              # dlopen with Android path rules (can reuse Linux)
```

CMake selects this set when `CMAKE_SYSTEM_NAME STREQUAL "Android"`, before the
generic `UNIX` branch.

---

## 11. Blocker summary

| # | Severity | Blocker | Source | Class |
|---|---|---|---|---|
| 1 | Hard | X11 `WindowManagerHelper` compiled on Android | `Platform/Linux/WindowManagerHelper.cpp`, `rts/System/CMakeLists.txt:135-141` | verified |
| 2 | Hard | `glad_glx.c` + GLX handler compiled on Android | `rts/lib/glad/CMakeLists.txt`, `rts/Rendering/GL/glxHandler.cpp` | verified |
| 3 | Hard | libunwind + lzma required (configure failure) | `rts/CMakeLists.txt:113-119` | verified |
| 4 | Hard | `execinfo.h`/`libunwind.h` in CrashHandler | `Platform/Linux/CrashHandler.cpp` | verified |
| 5 | Hard | DevIL, Fontconfig, EXPAT, Freetype, SDL2 must be Android builds | root `CMakeLists.txt:317-319`; `rts/builds/legacy/CMakeLists.txt:70-89` | verified |
| 6 | Hard (GUI) | Desktop-GL context via SDL; Android EGL is GLES by default | `GlobalRendering.cpp:494-639` | verified |
| 7 | Medium | No Android data dirs | `Platform/Misc.cpp:112-121`, `DataDirLocater.cpp` | verified |
| 8 | Medium | Affinity cpuset restrictions, `SCHED_BATCH` | `Platform/Threading.cpp:275-397` | device-dependent |
| 9 | Medium | SDL lifecycle/JNI/`SDL_main` | `Main.cpp:83` | verified |
| 10 | Medium | Touch input UI | `MouseInput.cpp`, `aGui/*`, `Rml/*` | verified |
| 11 | Low | Logcat logging | `Log/ConsoleSink.cpp` | verified |
| 12 | Low | MessageBox on Android | `Platform/Linux/MessageBox.cpp` | verified |

---

## 12. Validation criteria

- **Configure:** CMake configures with the NDK toolchain for `arm64-v8a`
  without resolving a host library.
- **Compile:** no X11, GLX, execinfo, libunwind, or host SDL headers in
  `compile_commands.json`.
- **Link:** `llvm-readelf -d` shows only Bionic/system libraries (`libc.so`,
  `libm.so`, `libdl.so`, `liblog.so`, `libandroid.so`, and GL/Vulkan libraries as
  applicable).
- **Run:** the headless binary starts under `adb shell`, initializes the VFS from
  the app data dir, and exits cleanly.
- **Determinism:** `tools/sync-test` (streflop cross-arch bit-exactness) passes
  against the committed x86_64 SSE reference.
