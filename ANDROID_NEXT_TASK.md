# Android Next Task

1. Commit and push the initial CMake/Android crash isolation and workflow as one reviewable implementation patch.
2. Inspect the single GitHub Actions run. If dependency installation or configuration fails, retrieve only failed-job logs, fix the root cause, and allow one corrective run.
3. Verify a produced binary via NDK `llvm-readelf` (`ELF64`, `AArch64`, Android system libraries only) and confirm artifact SHA is built from the recorded workflow commit. Then execute a bounded startup test on Android/adb if available.
4. Ask Savant to review the concrete source diff, especially crash-handler stubs and Android source selection; resolve substantive findings.
5. Replace placeholder crash reporting and verify Android paths/loading/thread semantics before proceeding to SDL/EGL graphics work.

Next patch adds Android EAS-compatible no-pinning topology, no-op affinity hooks, configure-log retention and stronger Android ELF checks. Savant source review found no synced-simulation effects. Current run 48982467604 remains queued with no runner; cancel only if replacing the stale queued revision with this reviewed update, then run exactly one current revision.

Corrective retry: remove obsolete setup-android `tools` package request (failed run 48983835595; sdkmanager said package not found). Retry once through GitHub Actions and inspect dependency setup, configure, compile and artifact checks.

Next retry replaces `lukka/run-vcpkg` (it rejected date tag 2025.01.13 as not a SHA1) with direct clone, exact resolved vcpkg commit `6f29f12e82a8293156836ad81cc9bf5af41fe836`, bootstrap, and binary cache. Then build dependency packages and engine.

CI run `48986334215` failed while compiling vcpkg `freeglut:arm64-android`; the install plan traced this to DevIL's default `jasper[opengl]` feature. Corrected dependency request to explicit `devil[core,libjpeg,libpng,tiff]`, preserving core image codecs and excluding JasPer/OpenGL/GLUT. Dispatch one corrective CI run, then inspect only its failed logs if needed.

CI run `48987585646` built dependencies but CMake configure failed because legacy SDL2/DevIL find modules did not resolve vcpkg Android package variables. Add Android-target-only file discovery under `vcpkg/installed/arm64-android`, pass explicit SDL2 and DevIL header/library cache values, then perform one corrective CI retry. Do not add host library paths.

CI run `48988452617` got past SDL2/DevIL discovery and stopped at FreeType. Extend Android vcpkg prefix discovery to `ft2build.h`/`libfreetype.a`, pass FindFreetype cache variables, and run the next single CI iteration.

CI run `48989161620` reached pr-downloader configuration and failed because Android curl was missing. Add `curl[core,ssl]`, target-only CURL and pkg-config discovery, and use dependency-spec-based vcpkg cache key. Continue through the next CI run; inspect static curl link closure in the resulting link step.

The first configure with curl reached engine variants: CMake found libcurl 8.11.1-DEV and configured core targets, then failed because the default `legacy` target requires desktop OpenGL/GLX. Limit the Android headless CI configure to `BUILD_spring-headless=ON` with legacy and dedicated variants OFF, then run the next CI iteration.

CI run `48992930086` reached compilation (196/1315 actions) and failed in pinned RmlUi with libc++ deleting `unique_ptr<DataExpression>` while the type is incomplete. Apply a minimal out-of-line default destructor patch in CI only, gated by the exact RmlUi submodule SHA, then retry once and continue from the next compile diagnostic.

CI run `48994744558` failed after applying the patch because out-of-line definitions were added without class declarations. Update the compatibility patch to declare destructors for both RmlUi owners of incomplete `DataExpressionPtr` (`DataViewCommon` and `DataViewText`) and define them out of line; verify patch application against the pinned submodule, then dispatch one corrective CI run.

The first revision of the corrected RmlUi patch (CI `48995716804`) had invalid placement because zero-context git hunks landed at EOF. Replace the patch-file mechanism with a SHA-guarded Python script using exact, unique text anchors. Script placement has been locally inspected against the pinned submodule; CI must verify application and compilation.

CI run `48996687315` passed the guarded RmlUi patch and reached roughly 425/1315 compile actions, then failed because `smmalloc.h` uses `std::is_trivial` and `std::is_standard_layout` without `<type_traits>`. Savant confirmed the minimal include fix. It is now added; commit and dispatch one Actions run, then continue from its actual compile/link result.

CI run `49000311482` validated the RmlUi fix, type-traits include, NDK setup, external Android dependencies, and CMake configure, then failed at `std::malloc`/`std::free` in `smmalloc_generic.cpp`. Savant reviewed the change from `<stdlib.h>` to `<cstdlib>` and confirmed it. Commit and push this fix, then follow its single Actions run through the actual compiler/link result.

CI run `49002302720` compiled through 730/1315 actions, confirming the `<cstdlib>` fix, then failed on missing `SDL2/SDL_rect.h`: SDL's root include directory was missing while the engine uses both `<SDL2/...>` and `<SDL.h>`. Workflow now passes both vcpkg include roots and asserts the SDL2 path exists; Savant reviewed and confirmed the include configuration. Push one corrective revision and continue its single Actions run through compilation/link and ELF checks.

CI run `49004425508` validated the two SDL include roots and compiled for about 17 minutes before libc++ rejected `SolLuaPlugin` destruction with its forward-declared `unique_ptr` instancer types. Savant reviewed the fix: declare `~SolLuaPlugin() override` in the header and default it in the source after `SolLuaInstancer.h` provides complete types. It is applied now; commit and push one corrective revision, then follow its Actions run through compile, link and ELF verification.

## Current state — 2026-12-13

Current source revision before the link-path change: `f82eb5916ecaa8d2d4960b400ad2c09171b2b2b2` on `android/arm64`, based on official upstream `c0406e7479274274e93872d798e12c84a6dc339c`. Apple Silicon checkout `E:\BAR` remains untouched at `main` / `a49a8ecc52`.

Run `49066725557` confirmed the vcpkg search path fix: curl and OpenSSL resolved. Final linking exposed missing PNG symbols from static DevIL and a Brotli decoder symbol from static curl. Workflow enables static dependency interfaces, installs DevIL's GIF dependency, and passes `--static` to pkg-config for curl's transitive archives. Run `49068856119` failed during configure because the Android cross-build did not auto-discover PNG, TIFF, JPEG, and GIF paths. Explicit prefix-only paths fixed those discoveries in run `49069928709`, but DevIL rejected the vcpkg libjpeg-turbo package because the finder required IJG JPEG 9.0. `FindDevIL.cmake` now relaxes that version check on Android only, where vcpkg's libjpeg-turbo reports its compatible libjpeg 6.2 API; desktop checks remain unchanged. Commit and push, then validate configure, compile, link and artifact checks in one Actions run.

If it fails, inspect only relevant compiler/linker diagnostics, ask Savant to review the focused correction, and issue one corrective retry. If it succeeds, verify artifact source revision and SHA-256, ELF64/AArch64 interpreter and dynamic dependencies, then attempt an Android-compatible startup smoke test if a runner/device is available. Do not proceed to graphics integration until the headless artifact is verified.

No linked engine, Android binary, runtime smoke test, graphics context, APK, or device validation is currently verified.


Run 49072892141 stopped in CMake configure on mixed target_link_libraries signatures for engine-headless. The extra Android static archives now use the existing plain signature. Retry once and continue through compilation, final link, ELF checks, and source-revision verification.


## Current milestone — 2026-12-13

The Android ARM64 headless artifact is built and verified through Actions run 49073510385, with ELF and checksum independently checked and a successful --sync-version smoke test on Poco X7 Pro model 2412DPC0AG. Next milestone: add a separate Android SDL application path and validate surface/activity lifecycle, then establish an EGL context before graphics backend selection. No rendering, touch input, audio, APK, game-content loading, or gameplay has yet been tested.
