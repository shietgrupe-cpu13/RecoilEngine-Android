# Android Build Status

Date: 2026-12-12. Branch `android/arm64`, upstream base `c0406e7479274274e93872d798e12c84a6dc339c`.

Implementation: first Android CMake source-selection and headless guards are present; Android crash handling is a no-stacktrace placeholder. Workflow `.github/workflows/android-headless.yml` requests NDK r28.2, Android API 26, `arm64-v8a`, Ninja, ccache, `NO_SOUND=ON`; it attempts to build external dependencies with vcpkg and then build `engine-headless`, inspect ELF header/dynamic section, and upload logs/artifact with source SHA.

Validation to date: `git diff --check` passed. No CMake configure, compilation, GitHub Actions result, artifact, ELF inspection, Android execution, or independent patch review has succeeded yet. Therefore milestone is incomplete; no successful build claim.

## Update — 2026-12-12 implementation patch

Savant independently reviewed Android topology and threading changes. Android now reports no thread pinning and uses neutral topology data rather than inferring P/E cores from Linux sysfs; affinity query/set APIs are no-ops on Android while Linux behavior is unchanged. The reviewer found these choices consistent with Android scheduler policy and confirmed no synced simulation code is touched. Review is source-only; build validation remains required.

Workflow artifact checks now include ELF machine, Android interpreter, dynamic dependencies, artifact SHA and source revision. Configure output is retained even when configuration fails. Run `48982467604` is still queued with runner id `0` and no steps. No success is claimed.

CI run `48983835595` failed before NDK installation. Failed step: `android-actions/setup-android@v3`; exact cause from job logs: action default requested obsolete SDK package `tools`, and sdkmanager returned `Warning: Failed to find package 'tools'` (exit 1). Corrected workflow to request only `platform-tools`; NDK and CMake versions remain explicitly installed in the following step. This was infrastructure setup failure, not a compiler/build result. One corrective retry is being dispatched.

CI run `48985286838` passed Android SDK/NDK setup and CMake/Ninja setup, then failed in `lukka/run-vcpkg@v11`: it requires a full 40-character vcpkg commit SHA; workflow supplied a date tag. Resolved vcpkg tag `2025.01.13` to immutable SHA `6f29f12e82a8293156836ad81cc9bf5af41fe836`. Replaced the action with explicit clone/checkout/bootstrap and an Actions cache for vcpkg binary artifacts. Dependency build/configure/engine compile still have not started.

CI run `48986334215` reached vcpkg dependency compilation then failed building `freeglut:arm64-android`. The vcpkg install plan showed it was selected by DevIL's default `jasper` feature (`jasper[opengl]`), introducing an irrelevant desktop OpenGL/GLUT dependency into this headless build. Workflow now requests `devil[core,libjpeg,libpng,tiff]`, disabling DevIL default features while retaining the image codecs used by the engine, and keeps SDL2 for headless stub headers. No CMake configure or engine compilation has yet occurred. A single corrective CI run is next.

CI run `48987585646` successfully built the Android vcpkg dependency set and passed the explicit DevIL feature selection. CMake configuration then failed before compilation: SDL2's legacy finder requires `SDL2_INCLUDE_DIRS`, `SDL2_LIBRARY`, and `SDL2_LIBRARIES`; the project's DevIL finder similarly requires the `il.h`, IL and ILU paths. Android packages were installed but the legacy find modules did not discover them through the NDK cross-toolchain search. Savant's read-only review confirmed the finder mismatch as likely cause and advised target-only explicit path hints (or adapting finders), without host library paths. The next patch discovers these headers and static archives only under `vcpkg/installed/arm64-android`, exports the exact paths to CMake, and fails early if any are absent. No engine compilation has started.

CI run `48988452617` passed vcpkg dependency installation and the explicit Android SDL2/DevIL path checks; CMake proceeded into engine configuration and then failed at the required FreeType package (`FREETYPE_LIBRARY` and `FREETYPE_INCLUDE_DIRS` missing). This confirms the prior finder fix advanced configuration. The next patch extends the target-prefix-only discovery to FreeType's `ft2build.h` and `libfreetype.a` and passes CMake's corresponding cache variables. No C++ engine compilation has started.

CI run `48989161620` passed vcpkg package installation and configure-time discovery for SDL2, DevIL and FreeType. Configuration then stopped in the pinned pr-downloader submodule because Android libcurl was not provisioned (`CURL_LIBRARY`/`CURL_INCLUDE_DIR` missing). The next patch adds vcpkg `curl[core,ssl]` for HTTPS, supplies Android-only curl header/archive paths, and restricts pkg-config metadata lookup to the Android vcpkg prefix. The vcpkg cache key now hashes a separate dependency specification so ordinary source/workflow fixes can reuse cached packages. Engine compilation has not started.

CI run `48990122319` installed Android curl and CMake found `libcurl 8.11.1-DEV`; prior DevIL, SDL2, and FreeType discovery also passed. Configuration next attempted the default desktop `legacy` variant and failed at its required OpenGL GLX lookup. The Android workflow targets only `engine-headless`, so it now explicitly disables `spring-legacy` and `spring-dedicated` and enables `spring-headless`. This is variant selection, not an OpenGL fallback. C++ engine compilation has not begun.

CI run `48992930086` configured the headless-only build and began compiling, reaching 196 of 1315 actions before the first compile error. Android NDK libc++ rejected the pinned RmlUi `DataViewCommon` implicit destructor because its `unique_ptr<DataExpression>` member is destroyed while `DataExpression` is incomplete. The pinned RmlUi commit is `2230d1a6e8e0848ed87a5761e2a5160b2a175ba4`; current RmlUi source contains the minimal remedy, an out-of-line defaulted destructor in `DataViewDefault.cpp` after `DataExpression.h` is included. CI now applies that one-line compatibility patch only after asserting the exact submodule SHA, keeping the repository's submodule pin unchanged. This is the first genuine Android compiler diagnostic; no link or artifact has completed.

Savant independently confirmed the out-of-line destructor fix is standards-correct and recommended guarding it with the pinned RmlUi SHA. The patch is stored in `.github/patches/rmlui-android-libcpp.patch`, and `git apply --check` passes against the locally fetched exact submodule commit; the submodule working tree is clean afterward. No local compilation was performed.

CI run `48994744558` applied the one-line destructor definition but compilation correctly rejected it as a definition of an implicitly declared destructor; the original incomplete-type error remained. The pinned header has two classes owning `DataExpressionPtr` (directly in `DataViewCommon`, nested in `DataViewText::DataEntry`). The correction now explicitly declares both virtual destructors and defines them out of line in the translation unit that includes `DataExpression.h`. The generated patch passes `git apply --check` against pinned RmlUi `2230d1a6e8e0848ed87a5761e2a5160b2a175ba4`; CI compilation remains unverified.

Savant reviewed the corrected patch and confirmed both destructor declarations are required, the overrides are valid because `DataView` has a virtual destructor, and source definitions are correctly placed after the `DataExpression.h` include. The patch applies cleanly against the exact pinned submodule. No engine compilation has yet verified it.

CI run `48995716804` showed the generated zero-context diff was unsafe: `git apply` placed the destructor declarations at the end of the header and definitions at the end of the source, outside their classes/namespace. The next patch replaces the diff with `.github/patches/apply_rmlui_android_libcpp.py`, which verifies the pinned submodule SHA and exact insertion anchors before editing. I ran the script against the exact submodule for source inspection only; the declarations landed within `DataViewCommon`/`DataViewText`, definitions after `DataExpression.h` within `namespace Rml`, and then I restored the nested submodule to its pinned clean state. No local compilation was performed.

CI run `48996687315` passed the guarded RmlUi source patch, dependency discovery, CMake configure, and progressed to about 425/1315 engine compile actions. Android NDK libc++ then reported `std::is_trivial` and `std::is_standard_layout` unavailable in `rts/lib/smmalloc/smmalloc.h`: the header uses both traits without including `<type_traits>`. Savant independently confirmed that explicit include is the minimal standards-correct fix and does not alter allocator logic or simulation. Added the include; the next Actions run will validate the fix and expose any subsequent compile/link blockers. Build, link, artifact and runtime validation remain incomplete.

CI run `49000311482` (source `516155a2b1c0eca250fd70b47ea2f0eb23f798fa`) passed Android SDK/NDK setup, the SHA-guarded RmlUi libc++ patch, pinned vcpkg bootstrap, Android dependency installation, target-only path discovery, and CMake configure. Compilation advanced beyond the previous missing-`<type_traits>` failure and stopped in `rts/lib/smmalloc/smmalloc_generic.cpp`: this file included C `<stdlib.h>` while calling `std::malloc` and `std::free`, which NDK libc++ does not expose through that header. Replaced it with `<cstdlib>` to match the `std::` calls. Savant reviewed the exact change and confirmed it is correct, limited, and behavior-preserving; it has not yet been compiler-validated. No artifact or Android runtime verification exists.

CI run `49002302720` (source `8123fffc7ad7d9e21f3a125fcdabc903033d9446`) passed Android/NDK setup, the guarded RmlUi patch, vcpkg dependency installation, and configure. Engine compilation advanced to 730/1315 actions and confirmed the `<cstdlib>` allocator fix by progressing beyond that file. It then failed because `GameControllerTextInput.h` requests `<SDL2/SDL_rect.h>` while workflow `SDL2_INCLUDE_DIRS` contained only vcpkg's `include/SDL2` directory; other engine files use `<SDL.h>`, which requires that directory too. Workflow now sets the CMake include list to both the vcpkg `include` root and `include/SDL2`, and checks `SDL2/SDL_rect.h` exists. Savant confirmed both include roots are needed and that a quoted semicolon-separated CMake list will pass through GITHUB_ENV safely. The workflow change still needs CI validation. No artifact or Android runtime verification exists.

CI run `49004425508` (source `692fa4f7928388ed394d9ebbdfb5b66acbbe8b67`) confirmed the SDL include-root fix: configuration and dependency installation passed, and the missing `SDL2/SDL_rect.h` error disappeared. The engine build ran about 17 minutes and then failed compiling `RmlUi_Backend.cpp`, where libc++ needed complete definitions for `SolLuaDocumentElementInstancer` and `SolLuaEventListenerInstancer` to destroy `SolLuaPlugin`'s `unique_ptr` members. `SolLuaPlugin.h` forward-declares those classes and relied on an implicit destructor. Added an explicit virtual destructor declaration and defaulted definition in `SolLuaPlugin.cpp`, which includes the complete instancer declarations. Savant reviewed and confirmed this is the correct ownership-preserving fix; it still needs CI compilation. No link, artifact, ELF or Android runtime verification exists.

## Update — 2026-12-13

Run `49051857912` (source `af13dbfcb83e469fe0fe82dd190d9860bb782996`) passed SDK/NDK setup, vcpkg dependency installation and CMake configure, then failed after 19m53s at `rts/Rml/SolLua/bind/ElementForm.cpp`: sol2 3.2.3's member-variable callback template could not be converted to Lua's `lua_CFunction` under NDK Clang. Run `49053859750` tested a binding-level getter/setter lambda workaround, advanced past that first file to 859/1315 compile actions, then failed in `Vector.cpp` at the same sol2 template callback conversion. This showed the issue is generic to sol2 member-variable callback registration. The binding-specific workaround was reverted. Commit `4ffbe95d0385448c1af8242a7a5586326d038f95` introduced noncapturing Lua callback thunks in both affected `select_member_variable` cases. Run `49055659084` compiled past that `sol2` error but then failed in `rts/System/SpringApp.cpp:17` because the file unconditionally included `X11/Xlib.h`; Android's sysroot has no X11. Savant confirmed Android SDL does not use Xlib, while Linux and OpenBSD need the existing XInitThreads behavior. Commit `d8e5b4f5c1489a57830d3ca96edbcd99333a59ab` excludes the Xlib include and XInitThreads call only on Android. Run `49057444511` passed the X11 source and exposed the next Bionic incompatibility: `DataDirLocater.cpp` includes unavailable `wordexp.h`. Commit `72748d2e7da83b718a7710ed51d37084ee155cea` keeps `wordexp(WRDE_NOCMD)` on desktop POSIX and adds an Android-only bounded path expander for HOME/tilde, `$NAME`, `${NAME}`, and unset/empty defaults without evaluating shell commands. Savant reviewed the fallback semantics and failure propagation. Run `49059931619` passed the path-expander source and failed in `CrashHandler.cpp`: `LOG_L` was incorrectly used with runtime integer levels and `LOG_LEVEL_WARNING`, while the macro expects `L_*` token names. Commit `4f4f514ae34822aa676bf3f988e67e752250d6fa` changes those calls to the integer-level `LOG_I` macro. Run `49061575074` passed the logger fix and failed compiling Linux `ThreadSupport.cpp` because Bionic has no `getcontext()`. Commit `f82eb5916ecaa8d2d4960b400ad2c09171b2b2b2` copies the `ucontext_t` supplied to the existing `SA_SIGINFO` suspend handler on Android, retaining Linux's `getcontext()` behavior. Savant confirmed the signal frame holds the interrupted context while the thread is suspended. Run `49063291866` is validating the change. No linked engine, ELF artifact, Android runtime test, or successful headless milestone is verified yet.


CI run 49063291866 compiled all 1315 Ninja actions through the final link step. Linking failed on -lcurl, -lssl, and -lcrypto because the Android vcpkg library directory was absent from executable linker search paths. The workflow now checks the expected OpenSSL archives and adds that library directory to the linker flags. This consolidated fix is pending CI validation; no artifact has been produced or verified.

CI run `49066725557` confirmed the library search path fix: curl and OpenSSL resolved, and the build reached the final link. The remaining undefined symbols are from PNG (used by static DevIL) and Brotli (used by static curl). The consolidated correction enables static dependency interfaces for the Android build, installs DevIL's GIF dependency required by its static finder, and asks pkg-config for curl's static transitive link requirements. This next revision remains uncompiled; the headless artifact is still unverified.

CI run `49068856119` installed the expanded dependency set but CMake configure stopped in `FindDevIL.cmake`: cross-build discovery did not find PNG, TIFF, JPEG, or GIF under the Android vcpkg prefix. The workflow now locates each target header and static archive in that prefix, checks them, and passes the module cache variables explicitly. This configure fix is pending CI validation; no engine compilation or artifact resulted from run 24.

CI run `49069928709` found the explicit PNG, TIFF, GIF, and JPEG paths, but DevIL still rejected JPEG because the project required package version 9.0 while Android vcpkg supplies libjpeg-turbo with the compatible libjpeg API version 6.2. `FindDevIL.cmake` now applies that relaxed version check only when `ANDROID` is true; desktop version requirements remain unchanged. The combined Android path and version adjustment has not compiled yet.


CI run 49070565229 compiled through the final link and reported unresolved Brotli/BZip2 symbols from FreeType, LZMA symbols from TIFF, and Android platform helper functions omitted by source selection. The current patch adds Android MessageBox and SDL-compatible WindowManagerHelper definitions, and appends the vcpkg Brotli decoder/common, BZip2, and LZMA archives to engine-headless. This combined source/link correction is not yet built; no binary is verified.


CI run 49072892141 stopped at CMake configure because the headless target used CMake's plain target_link_libraries signature before the Android-specific dependency append used the keyword signature. The combined platform/static-library changes did not reach compilation. The append now uses the established plain signature; next CI run will validate configuration and then compile/link.

## Verified headless milestone — 2026-12-13

Branch android/arm64, source commit 60711130902081df8fe2b1e903d257602a53be2d (upstream base c0406e7479274274e93872d798e12c84a6dc339c). GitHub Actions run 49073510385 completed successfully: NDK configure, external dependency installation, all 1317 Ninja actions, ELF verification, and artifact upload passed. Artifact ID: 16659437531; name: recoil-android-arm64-60711130902081df8fe2b1e903d257602a53be2d; compressed size: 114,433,819 bytes. The artifact source-revision.txt matches the run's source SHA. Independently extracted executable size: 442,498,552 bytes. SHA-256: 17c740085aefbbe1ed2f5c83c98e6b4b5d5d9f4671d9e689e6a8cebb3fdf6f0c, matching artifact.sha256.

Local readelf confirms ELF64 AArch64 PIE, interpreter /system/bin/linker64, and only Android system dependencies: libm.so, libdl.so, libz.so, libandroid.so, libc.so. No GL, X11, GNU unwind, or GNU C++ runtime dependency is present. The artifact ran on the connected Poco X7 Pro (model 2412DPC0AG) with a temporary write directory and --sync-version; exit code 0 and output: 6071113 android/arm64. The temporary device executable was removed. This verifies native process startup on the target, not game data, graphics, input, audio, or gameplay.

## Graphics feasibility check - 2026-12-13

Connected Poco X7 Pro (2412DPC0AG) reports the Mali-G720 MC7 Vulkan driver and
Android GLES capability value 3.2. The Vulkan JSON reports that the device
lacks `fillModeNonSolid`, `alphaToOne`, and `shaderClipDistance`. Mesa documents
these as required even for Zink's minimum OpenGL 2.1 feature level, so the
stock driver is not currently a viable Zink basis for Recoil. Full device
observations and the SDL/EGL diagnostic milestone are in
`ANDROID_GRAPHICS_RESEARCH.md`. No graphical build, APK, EGL context, or renderer
has been implemented or validated yet.

## SDL/EGL probe implementation — pending validation

Added `android/sdl-probe/` with an SDLActivity-based Android application that
requests GLES 3.2, captures GL vendor/renderer/version/extensions, paints a
frame, and logs app/focus/window lifecycle events. It stops rendering while
backgrounded. `.github/workflows/android-sdl-probe.yml` builds an arm64-v8a APK
with NDK r28 and SDL 2.30.11 pinned to commit
`fa24d868ac2f8fd558e4e914c9863411245db8fd`; the workflow checks APK native
libraries and records source checksums. The patch is not compiled yet, and no
APK or on-device EGL result is verified. The next gate is one Actions build,
then install and lifecycle/context verification on the Poco.
## SDL probe CI attempt — 2026-12-13

Actions run `49077732750` failed before staging or compilation: Gradle setup
rejected the unused `gradle-wrapper.jar` included in the pinned SDL template
checkout. The failing log identified only
`.ci-sdl/android-project/gradle/wrapper/gradle-wrapper.jar`; NDK/SDK setup and
SDL checkout passed, and no APK was produced. The workflow now removes that
unused template wrapper before Gradle setup. One corrective run is pending; no
probe binary or device result is verified.
## SDL/EGL probe verified on target — 2026-12-13

Initial Actions attempt `49077732750` failed before compilation because the Gradle setup action rejected SDL's unused template wrapper JAR. Removed that unused JAR from the temporary CI checkout. Corrective Actions run `49077898755` succeeded at source commit `8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668`. Artifact ID `16661015902`, name `recoil-android-sdl-probe-8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668`. The 2,279,447-byte APK SHA-256 is `f97fafdf4bb92914a77f6f0b27a426332085842ed68559a9431ae4bd3cb92b06`, matching `apk.sha256`; `source-revision.txt` matches the run head and `sdl-source-revision.txt` matches pinned SDL commit `fa24d868ac2f8fd558e4e914c9863411245db8fd`.

The APK installed successfully on Poco X7 Pro `2412DPC0AG`, Android API 37. Extracted `libmain.so` is ELF64 AArch64 and its dynamic dependencies are Android system libraries plus SDL2/GLESv3. Device logcat confirms SDL 2.30.11, drawable size 2582x1090, GL vendor `ARM`, renderer `Mali-G720 MC7`, version `OpenGL ES 3.2`, GLSL `OpenGL ES GLSL ES 3.20`, and 115 extensions. The app rendered continuously; after HOME/background and foreground, SDL reported `context_usable=1` and the GLES 3.2 version. The process remained alive. Filtered logcat evidence is in the local artifact directory `.ci-sdl-probe-run-49077898755/` and is not committed.

This verifies the SDL Android Activity, surface drawing, GLES context creation, and pause/resume context check. It does not verify engine rendering, explicit EGL surface destruction/recreation, content loading, input, audio, or gameplay. The device probe is diagnostic only.
## Renderer gap audit — 2026-12-13

The renderer sources default to desktop OpenGL 3.0 compatibility mode
(`ForceCoreContext=0`). Initial search-hit counts across Rendering/Game/Lua
include 45 `glBegin`, 173 `glMatrixMode`, 41 `glPushAttrib`, 39
`glEnableClientState`, 35 `GL_QUADS`, and 110 `glPushMatrix` matches. This is
not a full call graph, but proves that an SDL GLES context cannot directly run
the current renderer. A feature-by-feature GLES compatibility plan or a viable
Zink alternative is still required. No engine rendering has been tested.

## GLES shader probe update — 2026-12-13

Commit `4747e62e8db9010ce6279f646811638a6d473301` added desktop GLSL 4.30 and
GLES 3.20 compile/link diagnostics plus a multi-draw-indirect extension check.
Actions run `49079129990` compiled but failed to link because the NDK make
project does not link libc++ and the probe had introduced `std::string`.
Corrective commit `1a19d8c6792930f6e1bc802a4c262dd81c855cac` replaced dynamic
strings with fixed-size log buffers. The one corrective retry, run
`49079333558`, succeeded. Its APK artifact source revision matches the commit;
the APK SHA-256 is
`c4513a17ac0786b0cc56879f5476656eff43e25f6a8702f24462b2f164f8ebc9`.

This is a diagnostic APK, not an engine renderer build. Run `49079333558` was
installed and run on the Poco: desktop GLSL 4.30 rejection was expected, but
the GLES probe incorrectly placed a newline before `#version`, invalidating
the GLES shader result. The extension scan independently reported no
multi-draw-indirect extension. Commit
`cce080ba404de942c33b07e5ab7349f2c1ea1b3d` fixes the string placement, and run
`49079852116` built the corrected APK. Android canceled its install with
`INSTALL_FAILED_USER_RESTRICTED`; corrected GLES shader capability results
remain pending. Hosted Actions runners cannot read local
`D:\Games\BAR\Beyond-All-Reason\data`; compilation and the prior headless
startup smoke test do not require game content. Keep content validation on a
local device or use a private self-hosted runner if CI content-loading tests
become necessary.

## Android graphical target compile — 2026-12-13

Actions run `49082827884` at source `f978cf6cd4a14af4ed8b4d653e4154620a85e885` passed NDK r28 setup, Android dependency installation, and CMake configuration. The engine build reached 1,224 of 1,799 Ninja actions before failing in `CFontTexture.cpp`: `FcConfig` was used by the handler's getter and member outside `USE_FONTCONFIG` guards, even though Android intentionally excludes Fontconfig. No artifact verification occurred. The current corrective source change guards those members and provides a false-returning capability stub when Fontconfig is unavailable; desktop Fontconfig code remains guarded as before. `git diff --check` passes. Savant review and one corrective Actions run are pending. This run did not require BAR game files.
