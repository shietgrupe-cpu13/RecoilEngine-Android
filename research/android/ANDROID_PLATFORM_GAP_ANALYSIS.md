# Android Platform Gap Analysis

**Repository:** `shietgrupe-cpu13/RecoilEngine-Android`
**Worktree:** `E:\BAR-SAVANT`, branch `research/android-port-audit`
**Baseline commit:** `a49a8ecc5265c4dd3f8d0016d90b32e81e22c73b`
**Upstream reference:** `beyond-all-reason/RecoilEngine` master `c0406e7479274274e93872d798e12c84a6dc339c` (local ref, 2026-12-10)
**Target:** Poco X7 Pro (Dimensity 8400-Ultra, Mali-G720, Android 16 / API 36), `arm64-v8a`

> Evidence rule: every claim below is tagged **[verified]** (read from source in this
> worktree), **[upstream]** (read from the local upstream/master ref), **[docs]**
> (from `docs/` in the fork), or **[needs verification]** (platform behavior that
> must be confirmed against the pinned NDK/device; not assumed).

---

## 1. Core finding: Android is not desktop Linux

Android defines `UNIX` in CMake (the Android toolchain sets
`CMAKE_SYSTEM_NAME=Android`, and CMake treats it as a Unix-like system). The engine
therefore takes its **Linux** branch in every platform dispatch. That branch is a
desktop Linux implementation, not a Bionic implementation. The correct model is a
**new `Platform/Android` platform**, selected explicitly, that reuses only the
portable pieces of the Linux code.

**[verified]** `rts/System/CMakeLists.txt:207-236` selects platform sources:
- `if (APPLE)` → Mac sources
- `elseif (UNIX)` → Linux sources
- `elseif (WIN32)` → Windows sources

On Android `UNIX` is true, so the following desktop-Linux files are compiled
**[verified]** `rts/System/CMakeLists.txt:135-141,164-169`:

| File | Why it fails or misbehaves on Android |
|---|---|
| `Platform/Linux/WindowManagerHelper.cpp` | `#include <X11/Xlib.h>` and GLX/Xlib calls (`XInternAtom`, `XChangeProperty`, `XGetWindowProperty`). No X11 on Android. **Hard compile failure.** |
| `Platform/Linux/MessageBox.cpp` | Spawns `zenity`/`kdialog`/`xmessage`. Compiles, but does nothing useful on Android. |
| `Platform/Linux/CrashHandler.cpp` | `#include <execinfo.h>` and `#include <libunwind.h>`; uses `backtrace()`, `backtrace_symbols()`, `unw_*`. Neither is a supported NDK app dependency. **Hard compile/link failure** (also required via `find_package_static(Libunwind ...)`). |
| `Platform/Linux/Futex.cpp` | `#include <linux/futex.h>`, `syscall(SYS_futex, ...)`. The NDK ships Linux UAPI headers and aarch64 has `SYS_futex`; this is likely the *most* portable file, but the header/syscall availability must be confirmed at the pinned NDK. **[needs verification]** |
| `Platform/Linux/ThreadSupport.cpp` | `pthread_*`, `syscall(SYS_gettid)`, reads `/proc/<pid>/task/<tid>/status`. Mostly Bionic-compatible; `/proc` self-inspection works on Android. |
| `Platform/Linux/CpuTopology.cpp` | Reads `/sys/devices/system/cpu/...` (online, thread_siblings_list, cache sizes). Works on Android in principle, but Android uses heterogeneous big.LITTLE clusters and may restrict some sysfs files. Needs an Android-specific core-type classification (see §4). |

Additionally, common sources contain desktop-Linux assumptions:

- **[verified]** `rts/System/Platform/Threading.cpp:394` calls
  `pthread_setschedparam(..., SCHED_BATCH, ...)`. `SCHED_BATCH` is a Linux
  scheduler policy; whether Bionic's `<sched.h>` exposes it and whether Android
  permits it must be guarded. **[needs verification]**
- **[verified]** `rts/System/Platform/Misc.cpp:112-121` computes the user dir via
  `getpwuid(getuid())->pw_dir`. On Android this returns `/`, which is not
  writable. Android must supply its own user/data directory.
- **[verified]** `rts/System/Platform/SharedLib.cpp` uses `Linux/SoLib.cpp`
  (`dlopen`/`dlsym`) on all non-Windows platforms. `dlopen` works on Android, but
  library paths differ (only the APK native lib dir and system libs are
  loadable).
- **[verified]** `rts/lib/glad/CMakeLists.txt` adds `glad_glx.c` whenever
  `UNIX AND NOT MINGW AND NOT APPLE` — i.e. on Android. `glad_glx.c` uses GLX,
  which does not exist on Android. **Hard compile failure.**
- **[verified]** `rts/Rendering/GL/glxHandler.cpp` is guarded by
  `!HEADLESS && !_WIN32 && !__APPLE__` and includes `<glad/glad_glx.h>`. It must
  additionally exclude Android.
- **[verified]** `rts/CMakeLists.txt:113-119` requires `Libunwind 1.4.0` and
  `lzma` for every `UNIX AND NOT APPLE AND NOT OpenBSD` system, including Android.
  The NDK has neither a linkable libunwind nor lzma.

---

## 2. Build system and toolchain

**[verified]** Root `CMakeLists.txt`:
- Requires CMake ≥ 3.27 (line 1) and C++23 (lines 3-5).
- Architecture gate (lines 111-119) accepts `arm64|aarch64|armv8` → `IS_ARM64_BUILD`.
  Android's `aarch64` satisfies this.
- `UNIX AND NOT MINGW` install path branch (line 126) applies to Android.
- `if (APPLE)` bundle handling is skipped on Android.
- `find_package(SDL2 MODULE)` (line 317) must resolve an **Android** SDL2.
- `find_package_static(DevIL 1.8.0 REQUIRED)` (line 319) must resolve an
  **Android** DevIL.
- `SPRING_DATADIR` is baked in via `-DSPRING_DATADIR=...` (line 232) on
  `NOT WIN32 AND NOT MACOSX_BUNDLE`, i.e. also on Android. This must point at a
  path that exists inside the APK/app data or be overridden at runtime.

Required additions:
1. An Android toolchain file invocation:
   `-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake`,
   `-DANDROID_ABI=arm64-v8a`, `-DANDROID_PLATFORM=android-<minSdk>`,
   `-DANDROID_STL=c++_static` (or `c++_shared` if packaging `libc++_shared.so`).
2. `CMAKE_SYSTEM_NAME=Android` awareness in root CMake (an explicit
   `ANDROID` branch before the generic `UNIX` branch).
3. A `Platform/Android` source set mirroring `Platform/Linux` and
   `Platform/Mac`.
4. Disabling X11/Xcursor (`rts/builds/legacy/CMakeLists.txt:85-89`), host
   Fontconfig/EXPAT/Freetype discovery, and the libunwind requirement.
5. Static/shared policy: Android app native code is normally a shared library
   loaded by the Java Activity; a standalone executable only runs from
   `adb shell`/Termux. The headless milestone can produce an executable for
   `adb shell`; the GUI milestone must be a shared library (`libmain.so`) plus
   APK.

**Minimum SDK:** Android 16 target. A practical floor is API 24-26 (SDL2's
Android support is fine there); API 26+ avoids several `pthread_setname_np`
guards. Exact floor is a product decision, not yet made. **[needs decision]**

**16 KB page size:** Android 15+ introduced 16 KB page-size devices; Google
requires apps targeting Android 15+ to be 16 KB compatible. The link must use
`-Wl,-z,max-page-size=16384` (or the NDK's 16 KB-compatible toolchain setting)
for the GUI APK. This is a packaging requirement, not an engine-code change.

---

## 3. Bionic libc compatibility

| Area | Source | Android status |
|---|---|---|
| pthreads, mutexes, condvars | `rts/System/Platform/Threading.h`, `SpringThreading.h` | Compatible. |
| futex | `Platform/Linux/Futex.cpp` | Kernel futex exists; `linux/futex.h` and `SYS_futex` availability **[needs verification]**. |
| `sched_getaffinity`/`sched_setaffinity` | `Platform/Threading.cpp:266-308` | Available since API 21. Android restricts affinity to the app's allowed CPU set; calls can fail with `EPERM`/`EINVAL`. Code already handles failure (returns 0), but the retries/log spam must be bounded. |
| `SCHED_BATCH` | `Platform/Threading.cpp:394` | Bionic may not define it; policy may be rejected. Guard with `#ifdef SCHED_BATCH`. **[needs verification]** |
| `pthread_setname_np` | `Platform/Threading.cpp:515` | Available on modern Bionic (API 26+). Guard for lower minSdk. |
| `getpwuid`/`getuid` | `Platform/Misc.cpp:119` | Present but returns `/` as home. Not usable for data dirs. |
| `realpath`, `pathconf` | `Platform/Misc.cpp:154-218` | Present. |
| `execinfo`/`backtrace` | `Platform/Linux/CrashHandler.cpp:17` | Not a supported NDK dependency. Replace. |
| `libunwind` | same + `rts/CMakeLists.txt:113` | Not shipped for apps. Replace with a no-op or NDK `unwind.h`. |
| `<ucontext.h>` | `Platform/Linux/ThreadSupport.h` | Bionic provides `ucontext.h`; `getcontext`/`makecontext` were historically absent. Must verify whether the engine's thread-suspend path uses them. **[needs verification]** |
| `dlopen`/`dlsym` | `Platform/Linux/SoLib.cpp` | Works, but only system libs and the app's native lib dir are loadable. |
| locale / `std::locale` | `Main.cpp` (`setlocale`) | Bionic has limited locale support; engine already uses UTF-8 internally. |
| `/proc` self-inspection | `Platform/Linux/ThreadSupport.cpp` | Works for the app's own process. |
| `/sys` CPU topology | `Platform/Linux/CpuTopology.cpp` | Partially readable; some files may be denied by SELinux. Must fall back gracefully. |

---

## 4. Threading, CPU topology and scheduling

**[verified]** `rts/System/Platform/Linux/CpuTopology.cpp`:
- Reads `/sys/devices/system/cpu/online` (line 36) with a fallback.
- Reads `topology/thread_siblings_list` (line 105) and cache sizes
  (`index2/index3/size`, lines 199-306).
- Has ARM core-type classification by cache size
  (`detect_arm_core_types`, line 335) — efficiency vs performance masks.

On Android this is broadly usable but:
- Big.LITTLE clusters on Dimensity 8400 are 1+3+4 (one prime A725, three A725,
  four A520). Cache-size heuristic may classify the prime and the A725 cluster
  identically.
- Android's scheduler already places tasks; aggressive pinning can hurt.
- Thread affinity is constrained to the process's cpuset.

Recommended Android behavior: read topology for reporting, but default
`ThreadPin` policy to **no pinning** (or "any performance core"), and let the
Android scheduler handle big.LITTLE placement. Keep an override for
experiments.

Futex-based synchronization (`spring_futex`, `linux_signal`) is the sync
primitive used by the thread pool. If `linux/futex.h` is unavailable, the
portable fallback is `std::mutex`/`condition_variable`, which is a behavior-neutral
change outside synced simulation code but must be benchmarked.

---

## 5. Signals, crash handling and stack unwinding

**[verified]** `Platform/Linux/CrashHandler.cpp` depends on `execinfo.h`,
`libunwind.h`, `dlfcn.h`, `sys/resource.h`. The macOS handler is a separate
implementation (`Platform/Mac/CrashHandler.cpp`) that includes the Linux unit
conditionally.

Android requirements:
- A dedicated `Platform/Android/CrashHandler.cpp`.
- Unwinding options: (a) no-op/structured log-only handler; (b) NDK
  `<unwind.h>` `_Unwind_Backtrace`; (c) tombstoned/libunwindstack via platform
  APIs (not NDK-stable). Recommended first milestone: log-only handler +
  `__android_log_print` + tombstone-friendly signal re-raise.
- Remove the libunwind/lzma requirement for Android in `rts/CMakeLists.txt`.

---

## 6. Filesystem, storage and VFS

**[verified]** `rts/System/FileSystem/DataDirLocater.cpp`:
- Non-Windows path adds `$XDG_CONFIG_HOME/spring`, `~/.spring`, `/etc/spring/datadir`
  (lines 319-353), then the binary dir.
- `SPRING_DATADIR` / `SPRING_WRITEDIR` env vars are honored (lines 384-435).

On Android:
- There is no `$HOME`, no `/etc/spring/datadir`, and scoped storage forbids
  arbitrary writes.
- The correct writable root is the app-specific directory, supplied by Java
  (`Context.getFilesDir()`, `getExternalFilesDir()`) or SDL
  (`SDL_AndroidGetInternalStoragePath()`,
  `SDL_AndroidGetExternalStoragePath()`).
- BAR game content (multi-GB archives) should live in app-specific external
  storage (no runtime permission on modern Android) or be imported via SAF.
- `pr-downloader` writes through the same VFS paths; it must be pointed at the
  app data dir.
- `SPRING_DATADIR` should not be a compile-time host path on Android.

Recommended: an Android `Platform::GetUserDir()` returning the app data dir, and
`DataDirLocater` Android branch that adds only app-internal paths (plus an
optional user-supplied content dir).

VFS archive support itself (7z/zip/sdd) is platform-neutral; `minizip` + `7zip`
are vendored/buildable.

---

## 7. Logging and message boxes

**[verified]** `rts/System/Log/ConsoleSink.cpp` writes to `stdout`. On Android,
stdout is not visible (no console) unless redirected; logcat requires
`__android_log_write`.

- Add `Platform/Android/LogSink` using `__android_log_print` (tag e.g.
  `BAR`/`Recoil`).
- Keep the file sink (`infolog.txt`) writing to the app data dir.

**[verified]** `Platform/Linux/MessageBox.cpp` spawns desktop dialogs. Android
should implement `Platform::MsgBox` via `SDL_ShowSimpleMessageBox` (SDL's Android
backend shows a native dialog) or logcat-only in headless builds.

---

## 8. SDL2, lifecycle, JNI and input

**[verified]** The engine creates its window and GL context through SDL2
(`rts/Rendering/GlobalRendering.cpp:448-548,550-639`), uses `SDL_PollEvent`
(`SpringApp.cpp` event pump around lines 1100-1360), and presents with
`SDL_GL_SwapWindow` (`GlobalRendering.cpp:785`).

Android specifics:
- SDL2 on Android requires the Java `SDLActivity` glue and the native entry
  point renamed to `SDL_main` (via `<SDL_main.h>`). The engine defines plain
  `main()` in `rts/System/Main.cpp:83`. Either include `SDL_main.h` on Android or
  provide a JNI entry.
- The Activity lifecycle (pause/resume, surface destroy/recreate, audio focus,
  back button) must be integrated. The engine currently assumes a persistent
  desktop window.
- `SDL_SysWMinfo` on Android exposes `android.window` (`ANativeWindow*`), which
  is what an EGL surface would be created from.
- Input is mouse/keyboard-centric: `rts/System/Input/MouseInput.cpp`,
  `rts/aGui/*`, `rts/Rml/Backends/RmlUi_SystemInterface.cpp`, `SpringApp.cpp`.
  SDL2 synthesizes mouse events from touch by default, but BAR's UI (right
  click, drag selection, hotkeys, hover) needs a real touch control scheme.
  This is a product-level gap, not a compile issue.
- Android audio: OpenAL Soft has AAudio/OpenSL ES backends; SDL audio also
  works. Audio focus and device changes need handling.

---

## 9. Proposed `Platform/Android` contents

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

CMake: select this set when `CMAKE_SYSTEM_NAME STREQUAL "Android"`, before the
generic `UNIX` branch.

---

## 10. Blocker summary

| # | Severity | Blocker | Source |
|---|---|---|---|
| 1 | Hard | X11 `WindowManagerHelper` compiled on Android | `Platform/Linux/WindowManagerHelper.cpp`, `rts/System/CMakeLists.txt:135-141` |
| 2 | Hard | `glad_glx.c` + GLX handler compiled on Android | `rts/lib/glad/CMakeLists.txt`, `rts/Rendering/GL/glxHandler.cpp` |
| 3 | Hard | libunwind + lzma required | `rts/CMakeLists.txt:113-119` |
| 4 | Hard | `execinfo.h`/`libunwind.h` in CrashHandler | `Platform/Linux/CrashHandler.cpp` |
| 5 | Hard | DevIL, Fontconfig, EXPAT, Freetype, SDL2 must be Android builds | root `CMakeLists.txt:317-319`, `rts/builds/legacy/CMakeLists.txt:70-89` |
| 6 | Hard (GUI) | Desktop GL context through SDL; no desktop GL on Android | `GlobalRendering.cpp:494-639` |
| 7 | Medium | No Android data dirs | `Platform/Misc.cpp:112-121`, `DataDirLocater.cpp` |
| 8 | Medium | `SCHED_BATCH`, affinity restrictions | `Platform/Threading.cpp:275-397` |
| 9 | Medium | SDL lifecycle/JNI/`SDL_main` | `Main.cpp:83`, SDL usage |
| 10 | Medium | Touch input UI | `MouseInput.cpp`, `aGui/*`, `Rml/*` |
| 11 | Low | Logcat logging | `Log/ConsoleSink.cpp` |
| 12 | Low | MessageBox on Android | `Platform/Linux/MessageBox.cpp` |

---

## 11. Validation criteria

- **Configure:** CMake configures with the NDK toolchain for `arm64-v8a`
  without resolving any host library.
- **Compile:** no X11, GLX, execinfo, libunwind, `SCHED_BATCH`, or host SDL
  headers in the compile commands.
- **Link:** `llvm-readelf -d` shows only Bionic/system libraries
  (`libc.so`, `libm.so`, `libdl.so`, `liblog.so`, `libandroid.so`, `libEGL.so`,
  `libGLESv2.so`/bundled GL, `libvulkan.so`, `libc++_shared.so` if dynamic).
- **Run:** the headless binary starts under `adb shell`, initializes the VFS
  from the app data dir, and exits cleanly.
- **Determinism:** `tools/sync-test` (streflop cross-arch bit-exactness) passes
  on the Android build against the committed x86_64 SSE reference.
