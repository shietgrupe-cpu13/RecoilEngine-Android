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
