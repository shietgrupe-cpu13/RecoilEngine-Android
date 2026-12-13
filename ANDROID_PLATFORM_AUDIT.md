# Android Platform Audit (implementation update)

Baseline is official upstream `c0406e7479274274e93872d798e12c84a6dc339c`. Independent Savant audit commit `3dbd3ba0ab69a98c2a9aaf0085c88c931acf8c32` confirmed upstream already includes ARM64/SSE2NEON and deterministic FP foundations. Apple Silicon work remains isolated in `E:\BAR` `main` (`a49a8ecc52`); no transplantation was performed.

Implemented source-level adaptations in this branch:
- `rts/System/CMakeLists.txt`: explicit `ANDROID` branch; reuse Linux CPU topology, futex, threading, and dlopen loader sources; exclude desktop Linux signal crash handler, message box, and X11 window manager helpers.
- `rts/System/Platform/Android/CrashHandler.cpp`: temporary Android definitions avoid Linux `execinfo`/libunwind implementation. Stacktraces are explicitly reported unsupported; this is a placeholder and must be replaced or provide useful NDK diagnostics.
- `rts/CMakeLists.txt`: omit generic UNIX libunwind/lzma linkage on Android.
- `rts/lib/glad/CMakeLists.txt`: Android does not compile GLX loader.
- `rts/builds/headless/CMakeLists.txt`: Android headless does not require desktop OpenGL discovery.

External dependency facts: engine still requires DevIL and zlib; FreeType is found under `rts/lib`; headless stubs require SDL2 headers even with `NO_SOUND=ON`. CI currently attempts to build DevIL/zlib/FreeType/SDL2 via Android vcpkg triplet. This provisioning is unverified and may be the first workflow failure. Rendering's GLX handler remains part of graphics source set and is not yet integrated for Android; headless target must be checked to ensure it is excluded.

Not yet proven: NDK compilation, Bionic compatibility, Android startup, shared-library runtime, graphics, APK, or multiplayer determinism. `CrashHandler` API behavior and Android's `ThreadControls` declarations require compile validation.

Implementation update (2026-12-12): Savant reviewed Android no-pinning topology and Threading.cpp guards. The review found no simulation impact, with remaining need for compiler/runtime proof. Android CPU topology returns no synthetic system-wide mask; affinity reporting and setting are no-op to leave placement to Android EAS. Workflow checks the `/system/bin/linker64` ELF interpreter, rejects desktop GL/X11/GNU libstdc++/libunwind dependencies, and records configure diagnostics.

CI finding: setup-android action defaults to the obsolete `tools` SDK package. GitHub run 48983835595 log shows sdkmanager failure at that step before NDK/CMake dependency installation. Workflow now requests `platform-tools` only, with NDK 28.2 and CMake explicitly installed afterward. No configure or compile was attempted in that run.

CI dependency bootstrap correction: run 48985286838 reached NDK/CMake successfully, then vcpkg action rejected date tag because it requires 40-char SHA. The vcpkg 2025.01.13 tag resolved to `6f29f12e82a8293156836ad81cc9bf5af41fe836`; workflow now clones and checks out that SHA directly and bootstraps vcpkg, with vcpkg binary caching. No Android compile has occurred yet.

CI dependency/configuration evidence (2026-12-12): the Android vcpkg dependency set builds successfully, including explicit DevIL image-codec features (no JasPer/OpenGL), SDL2, FreeType, and curl with SSL. The workflow now supplies target-only package header/archive locations because upstream legacy find modules did not automatically find vcpkg packages under the NDK toolchain. CMake found libcurl in run `48990122319`; configuration then failed because the project configures desktop `legacy` by default and its build file requires OpenGL/GLX. The headless-only CI now disables `spring-legacy` and `spring-dedicated` and keeps `spring-headless` enabled. No engine compile or artifact is verified yet.

Compiler finding: the first Android headless build reached source compilation after CMake configuration. NDK libc++ rejected RmlUi's implicit `DataViewCommon` destructor because `DataExpression` was incomplete where `unique_ptr` destruction instantiated. Current RmlUi upstream has an out-of-line defaulted destructor after the complete type include; CI now applies that one-line compatibility patch only when the pinned submodule SHA matches `2230d1a6e8e0848ed87a5761e2a5160b2a175ba4`. The submodule pointer remains unchanged. Patch application and remaining compilation are not yet verified.

Savant reviewed the pinned RmlUi destructor workaround as a narrow and valid fix. CI patch application is guarded by the exact submodule SHA; local `git apply --check` against that commit passed. No local build was run.

RmlUi patch correction: CI run `48994744558` confirmed the source application worked but Clang rejected the definitions because their destructor declarations were absent from the classes. The patch now declares both `DataViewCommon` and `DataViewText` destructors (both classes own a `unique_ptr<DataExpression>`, directly or through a nested vector entry) and defines them in the source file after `DataExpression.h` is included. Patch application passes locally against the exact pinned SHA; the corrected code has not yet compiled.

Savant reviewed the corrected RmlUi compatibility patch: both `DataViewCommon` and `DataViewText` need explicit out-of-line destructors; the definitions follow the source include of `DataExpression.h`. Exact SHA guard and local patch applicability remain intact.

Android NDK Clang compatibility finding (runs `49053859750` and `49055659084`): sol2 3.2.3's member-variable callback function pointer conversion failed in multiple RmlUi bindings. Noncapturing callback thunks at both relevant `select_member_variable` sites preserve the selected template call and upvalue layout. Savant reviewed the fix; run `49055659084` compiled beyond those errors and then exposed another platform dependency.

X11 isolation finding (run `49055659084`): `rts/System/SpringApp.cpp` included `<X11/Xlib.h>` for `XInitThreads()` on all non-Apple Unix variants. This is incompatible with the Android sysroot and unnecessary for SDL's Android backend. Commit `d8e5b4f5c1489a57830d3ca96edbcd99333a59ab` excludes the header and XInitThreads call on Android, retaining current Linux/X11 and OpenBSD behavior. Savant source-reviewed the guard. Run `49057444511` is the compilation check. No Android/Bionic runtime behavior is inferred from cross-compilation alone.

Bionic filesystem finding (run `49057444511`): `DataDirLocater.cpp` uses POSIX `wordexp.h`, which the Android NDK sysroot does not provide. Commit `72748d2e7da83b718a7710ed51d37084ee155cea` keeps the existing desktop `wordexp(WRDE_NOCMD)` path and adds an Android-only bounded expander for HOME tilde and environment-variable/default syntax used by data-dir configuration. It does not evaluate `$()` or backticks; malformed expressions return the original path. Savant reviewed the existing XDG fallback behavior and failure propagation. Run `49059931619` must validate compilation; this is not yet device/runtime proof.

Crash-handler logger finding (run `49059931619`): Android's stub called `LOG_L` with an integer runtime level and used `LOG_LEVEL_WARNING`, but `LOG_L` token-pastes symbolic `L_*` values. The compiler reported `LOG_LEVElogLevel` / `LOG_LEVE40`. Commit `4f4f514ae34822aa676bf3f988e67e752250d6fa` uses `LOG_I`, which accepts integer log levels and matches other platform crash handlers. Savant reviewed the change. Run `49061575074` is the compile check; Android crash capture remains a placeholder and no runtime behavior is yet proven.

Thread-suspend context finding (run `49061575074`): Android selected Linux `ThreadSupport.cpp`, where the SIGUSR1 `SA_SIGINFO` handler called `getcontext()`, unavailable in Bionic. Commit `f82eb5916ecaa8d2d4960b400ad2c09171b2b2b2` copies the interrupted `ucontext_t` from the handler's `pCtx` argument into `ThreadControls` on Android; non-Android Linux retains its existing `getcontext()` path. Savant confirmed the kernel context represents the interrupted thread and remains valid while it is suspended in the handler. Run `49063291866` validates compilation; suspended stacktrace behavior on Android is not runtime-tested.

The zero-context patch diff in CI run `48995716804` landed at file ends and did not modify the intended class declarations/namespace. The replacement is a SHA-guarded Python script with exact-count anchors. Local source inspection verified both declarations are inside their classes and both definitions follow the complete DataExpression include inside namespace Rml. Nested submodule sources were restored to the pinned clean state after inspection; no local compile occurred.


## Update — 2026-12-13 static linking and Android headless stubs

Run 49070565229 compiled the engine and reached the final link. Linker diagnostics traced unresolved Brotli and BZip2 symbols to the vcpkg FreeType archive, LZMA symbols to TIFF, plus missing Platform::MsgBox and WindowManagerHelper definitions because the Android source branch selected neither Linux desktop helpers nor Android equivalents. The current patch adds minimal Android implementations for message logging and window-manager helpers, and passes the static Brotli, BZip2, and LZMA archives to the headless executable after its existing libraries. These adaptations are source changes only; run 49070565229 did not produce a verified artifact.


Follow-up to run 49070565229: Android's selected platform source set omitted MessageBox and window manager helper definitions referenced by the headless-linked renderer. Android-specific logger-backed message reporting and window helper definitions are now selected. Static FreeType and TIFF also require Brotli, BZip2, and LZMA archives, which the workflow now appends to the final executable link. CI validation is pending.


## Verified native artifact and target smoke test — 2026-12-13

Actions run 49073510385 produced an ELF64 AArch64 PIE for API 26 with /system/bin/linker64 and Android-only NEEDED libraries. Artifact source SHA matches commit 60711130902081df8fe2b1e903d257602a53be2d; independently calculated executable SHA-256 is 17c740085aefbbe1ed2f5c83c98e6b4b5d5d9f4671d9e689e6a8cebb3fdf6f0c. The binary ran on the connected Poco X7 Pro (2412DPC0AG) with --sync-version, returning 6071113 android/arm64 and exit code 0. This is headless process startup only; Android SDL surface creation and renderer compatibility remain untested.

## Graphics capability evidence — 2026-12-13

`adb shell cmd gpu vkjson` on the connected Poco X7 Pro reports Mali-G720 MC7,
Vulkan 1.3.278, and the following relevant core feature results: `logicOp=1`,
`fillModeNonSolid=0`, `alphaToOne=0`, `shaderClipDistance=0`. Although the device
also reports some Vulkan features required by Zink GL 4.6, the missing baseline
features mean the stock driver cannot meet Mesa's documented Zink GL 2.1
requirements. `ro.opengles.version=196610` indicates Android GLES capability
3.2, but actual context creation and GL strings remain unverified. Details and
sources are in `ANDROID_GRAPHICS_RESEARCH.md`. No graphical application or
renderer has been implemented yet.

## SDL/EGL diagnostic implementation — pending validation

The SDL/EGL probe project is now implemented at `android/sdl-probe/`: it uses
SDL's Android Activity bridge, requests GLES 3.2 and logs actual GL details and
SDL lifecycle events. It is deliberately a separate diagnostic target and does
not modify Recoil's renderer. The dedicated Actions workflow pins SDL 2.30.11
to `fa24d868ac2f8fd558e4e914c9863411245db8fd`. Source review is complete; CI
compilation and device runtime validation are still pending.
## SDL/EGL milestone verified — 2026-12-13

The separate SDL2 Android probe built successfully through Actions run
`49077898755` and its APK installed/launched on the Poco X7 Pro. It created a
GLES 3.2 context (ARM / Mali-G720 MC7, GLSL ES 3.20), produced frames, and
reported a usable GL context after background/foreground. Source SHA, SDL pin,
APK hash, artifact ID, and device evidence are recorded in
`ANDROID_GRAPHICS_RESEARCH.md` and `ANDROID_BUILD_STATUS.md`. This is not an
engine renderer build. Recoil's desktop compatibility GL surface remains a
separate high-cost blocker.
## Engine renderer GLES gap — 2026-12-13

Although SDL/EGL and GLES 3.2 now work on the Poco, Recoil's renderer still
requests desktop OpenGL 3.0 compatibility by default. Text search across
Rendering/Game/Lua found dozens to hundreds of compatibility API references
including immediate-mode drawing, matrix stacks, attribute stacks, and legacy
client arrays. The GLES context is not a drop-in engine renderer. The current
milestone is a source/API inventory and a representative engine render test;
no renderer backend or compatibility shim has been implemented.