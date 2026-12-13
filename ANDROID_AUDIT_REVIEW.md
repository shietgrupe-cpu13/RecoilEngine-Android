# Android Audit Review (independent verification of Codex's audit)

**Author:** Savant (independent investigation)
**Worktree:** `E:\BAR-SAVANT`, branch `research/android-port-audit`
**Development foundation (agreed):** official upstream
`beyond-all-reason/RecoilEngine` master `c0406e7479274274e93872d798e12c84a6dc339c`
**Reference fork baseline:** `a49a8ecc5265c4dd3f8d0016d90b32e81e22c73b`
(Apple Silicon `main`, preserved as recovery baseline)
**Merge base:** `9bec68d3e3e814fe8ead272bddb59e2093af2afc`
**Divergence:** 117 fork-only commits, 231 upstream-only commits

> **Classification:** **[verified]** checked in source/git ·
> **[corrected]** an earlier finding that changed ·
> **[hypothesis]** unproven · **[device]** device-dependent.

---

## 0. Executive summary

Codex's core conclusions hold: the fork is not a clean patch stack over current
upstream; a wholesale merge is wrong; Android must be a first-class platform
rather than "Linux"; and the first milestone should be an NDK/Ninja/GitHub-
Actions cross-build of `engine-headless`.

Three corrections from this independent audit:

1. **The ARM64/NEON/streflop determinism foundation is already upstream.**
   PRs #2819, #2886, #2921 and #3075 are merged; the fork and upstream pin the
   same streflop and sse2neon submodule commits. Selective integration should
   focus on a handful of portable engine fixes, not ARM64 plumbing.
2. **`engine-headless` with `NO_SOUND=ON` still is not dependency-free.**
   `NO_SOUND=ON` does remove OpenAL/Ogg/Vorbis, but headless still needs SDL2
   headers, DevIL, FreeType, Zlib, pr-downloader, RmlUi, lunasvg and an OpenGL
   CMake package, and on Android it inherits libunwind+lzma (configure blocker)
   and, for GUI builds, X11/GLX.
3. **Graphics: Zink is blocked on the stock Mali driver; a GLES 3.2 compatibility
   layer is the viable direction.** The device was measured (independently
   re-verified here) to lack `fillModeNonSolid`, `alphaToOne` and
   `shaderClipDistance` — three features Mesa documents as required even for
   Zink's GL 2.1 minimum. There is no Vulkan renderer in the engine, and a GLES
   rewrite without a compatibility layer would shrink the API BAR depends on.
   Deep research is in `research/android/ANDROID_GRAPHICS_BACKEND_EVALUATION.md`.

---

## 1. Findings confirming Codex's audit

| Codex statement | Verification |
|---|---|
| Fork 117 ahead / upstream 231 ahead of merge base | **[verified]** `rev-list --count` |
| Not a clean patch stack; do not merge/rebase wholesale | **[verified]** fork-only commits are mostly macOS port/packaging/docs plus cherry-picked upstream fixes |
| Latest upstream master is the development baseline | **[verified]** upstream has newer fixes and the ARM64 foundation |
| Preserve `main` (Apple Silicon) as recovery baseline | Agreed; my worktree is a separate branch from the same baseline |
| C++23, CMake 3.27+ | **[verified]** root `CMakeLists.txt:1-5` |
| SDL2 via project FindSDL2 | **[verified]** `rts/build/cmake/FindSDL2.cmake` |
| ARM64 + SSE2NEON + streflop contract | **[verified]** upstream `CMakeLists.txt:439-460`, `TestCXXFlags.cmake:71-80` |
| CI is amd64/arm64 Linux + amd64 Windows, not Android | **[verified]** `.github/workflows/engine-build.yml` |
| Linux platform code is precedent, not Android equivalence | **[verified]** X11/GLX/libunwind dependencies |
| Headless dependency graph must be proven | **[verified]** it is not graphics/audio-free (§3) |
| Runtime dirs/logcat/APK lib dirs needed | **[verified]** `Platform/Misc.cpp:112-121`, `DataDirLocater.cpp`, `Log/ConsoleSink.cpp` |

---

## 2. Findings contradicting or correcting Codex's audit

1. **ARM64 transplantation is mostly redundant. [corrected]** Upstream already
   has `5ed2647d2d` (#2819), `74e145c707` (#2886), `98f6be2096` (arm64 CI),
   `e457c0042f` (#2921) and `7104ab1f76` (#3075). `git ls-tree` shows both repos
   pin streflop `570f86fb` and sse2neon `8721e979`. The remaining fork-only
   ARM64-relevant commits are general engine fixes (§3), not ARM64 plumbing.
2. **Headless is dependency-bearing. [corrected]** `rts/builds/headless/
   CMakeLists.txt` calls `find_package(OpenGL 3.0 REQUIRED)` and links
   pr-downloader, RmlUi, lunasvg and `engineCommonLibraries` (DevIL, Zlib, Lua,
   assimp…). `NO_SOUND=ON` removes only OpenAL/Ogg/Vorbis
   (`rts/System/Sound/CMakeLists.txt:18-22,26`). SDL2 headers are still needed by
   `headlessStubs` (`$<COMPILE_ONLY:SDL2::SDL2>`).
3. **The OpenGL CMake call is not the configure blocker it was assumed to be.
   [corrected]** CMake 4.4 `FindOpenGL.cmake` handles `CMAKE_ANDROID_NDK`
   (lines 373-479) and the version argument is not enforced (no `VERSION_VAR`,
   line 702). It should configure via Android EGL/GLES. The real GUI blocker is
   linking `OpenGL::GL`, which does not exist on Android.
4. **The libunwind requirement is a hard configure blocker [verified]**
   (`rts/CMakeLists.txt:113-119`), and GLX sources are a compile blocker for the
   `glad` target / GUI build, not necessarily for a targeted headless build.
5. **Cross-compilation alone proves nothing [verified conclusion].** Runtime
   Bionic behavior (dlopen namespaces, `/proc`, sysfs, storage) needs a device
   run; otherwise the milestone is "cross-built, runtime unverified".

---

## 3. Upstream ARM64 integration findings

### 3.1 Already upstream (do not duplicate)

| Upstream commit | Subject | Relevance |
|---|---|---|
| `5ed2647d2d` | ARM64 platform support with deterministic floating-point (#2819) | FPCR DN=1/FZ=0/RNE |
| `74e145c707` | ARM64/NEON platform support, streflop as submodule (#2886) | streflop + sse2neon wiring |
| `98f6be2096` | linux-arm64 CI (#2885) | arm64 CI precedent |
| `e457c0042f` | Multi-platform sync testing (#2921) | x86 vs NEON determinism gate |
| `7104ab1f76` | Sim/COB float-to-short UB fix (#3075) | Same class as the fork sweep |
| `37e13b5986` | `Platform.architecture` (#2825) | Lua platform reporting |

**[verified]** upstream `CMakeLists.txt:451-460` defines `SSE2NEON` and warns
against `SSE2NEON_PRECISE_*`; `TestCXXFlags.cmake:71-80` adds `-ffp-contract=off`
on ARM64. Streflop/sse2neon pins are identical to the fork.

### 3.2 Fork-only changes worth selectively transplanting

Checked by content against upstream/master; "not upstream" = absent from
`c0406e7479`.

| Fork commit | Subject | Files | Priority | Notes |
|---|---|---|---|---|
| `8a041014a2` | float→short UB sweep | `LuaSyncedMoveCtrl.cpp`, `LuaSyncedRead.cpp`, `GroundMoveType.cpp`, `HoverAirMoveType.cpp`, `IPathController.cpp` | **Under review for selective transplant** | Upstream fixed related sites (#3075, #3342) but still has `(short)float` at e.g. `LuaSyncedMoveCtrl.cpp:466`, `HoverAirMoveType.cpp:674-676`, `IPathController.cpp:57-59`. **Rebase hunk by hunk onto upstream and re-review each cast**; do not blind-cherry-pick. |
| `92085c2165` | geometry-shader stage probe | `LuaShaders.cpp`, `GlobalRendering.cpp/.h` | **Required if** Mali Vulkan lacks `geometryShader` | Upstream has no `supportGeometryShader` field |
| `329cf9f974` | restore uniforms before validating a re-linked program | `Rendering/Shaders/Shader.cpp` | Beneficial | Relevant when Zink/Mali re-links |
| `e34e563829` | LuaVAO primitive restart only strip/loop/fan | `LuaVAOImpl.cpp` | Beneficial (perf) | Upstream enables it unconditionally (`LuaVAOImpl.cpp:432,539`) |
| `f5096c79aa` | gl.Rect honors polygon mode on quad-lowering drivers | `LuaOpenGL.cpp` | Beneficial | Low risk on Zink |
| `90452b7178` | don't terminate on joinable ext threads at fatal exit | `Threading/ThreadPool.cpp` | Beneficial | `std::terminate` is platform-independent |
| `1818272882` | skip legacy ARB check on core profiles | `GlobalRendering.cpp` | Optional | Only if core fallback is used |
| `915127907e` | fail loudly on software GL fallback | `GlobalRendering.cpp` | Beneficial | Same failure mode on Android |
| `4d2977e7a8` | EdgeMoveWidth=0 disables edge scrolling | camera code | Optional | General bug fix; verify upstream |

### 3.3 Excluded (macOS-only presentation, LTO, or already upstream)

- **Excluded macOS/Metal/AppKit/CAMetalLayer/IOSurface presentation family:**
  `bcff0aa9d2`, `77f3e44f9d`, `40b383b431`, `f8d551888d`, `c2c4616e56`,
  `8b445660bf`, `51332d7186`, `89aa5f96dd`, `99cf5ba2ce`, `20c4307b0b`,
  `1a79856693`, `a1b5f573df`, `f53785f4ac`, `35153cbb47`, `2c32206212`,
  `f0d789bc51`, `d75d8bc223`, `d4f2459ce4`, `e5dc1ba5b8`, `7af944285c`,
  `ffa866b36d`, `8d5353e8ea`, `f512e2b428`.
- **Excluded LTO change:** `a8901cafac` (`streflop -fno-lto`) is a macOS
  ThinLTO workaround. It is **not** in the Android integration set; revisit only
  if an Android build enables LTO.
- **Excluded macOS QoS/topology:** `0d47dae897` (Mac P/E QoS).
- **Excluded macOS hypot shim:** `6ae1d61744`.
- **Already handled upstream (do not port):** `4eb5e95b02`
  (`views::enumerate`; upstream `RangesCompat.h` has its own libc++ fallback),
  `de69361239` (#3176; upstream `10819d872d`), `46fd050770` (#3167; upstream
  `4f036c530e`).

---

## 4. Android-specific source modifications (exact locations)

| # | File / line | Problem | Required change |
|---|---|---|---|
| 1 | `rts/System/CMakeLists.txt:135-141` | Linux X11 `WindowManagerHelper.cpp` selected when `UNIX` | Add `ANDROID` branch before `UNIX`; use `Platform/Android/*` |
| 2 | `rts/System/CMakeLists.txt:164-169` | Linux threading sources selected | Android set: futex/thread support only if NDK headers allow; Android crash handler |
| 3 | `rts/lib/glad/CMakeLists.txt` | `glad_glx.c` built when `UNIX AND NOT APPLE` | Exclude `ANDROID` |
| 4 | `rts/Rendering/GL/glxHandler.cpp:3-5` | GLX include/guard | Add `&& !defined(__ANDROID__)` |
| 5 | `rts/CMakeLists.txt:113-119` | Requires libunwind + lzma on non-Apple UNIX | Exclude Android; replace crash handler |
| 6 | `rts/System/Platform/Linux/CrashHandler.cpp:17,21` | `execinfo.h`, `libunwind.h` | New `Platform/Android/CrashHandler.cpp` |
| 7 | `rts/System/Platform/Threading.cpp:394` | `SCHED_BATCH` | Guard `#ifdef SCHED_BATCH`; ignore failure |
| 8 | `rts/System/Platform/Misc.cpp:112-121` | `getpwuid` home dir | Android branch returning app data dir |
| 9 | `rts/System/FileSystem/DataDirLocater.cpp:319-353` | XDG/home/`/etc/spring` | Android branch: app-internal dirs + optional user content dir |
| 10 | `rts/System/Log/ConsoleSink.cpp:43,58` | stdout logging | Add logcat sink |
| 11 | `rts/System/Platform/Linux/MessageBox.cpp:80,92` | zenity/kdialog | Android MessageBox via SDL or logcat |
| 12 | `rts/System/Main.cpp:83` | plain `main()` | Android `SDL_main`/JNI entry |
| 13 | `rts/Rendering/GlobalRendering.cpp:494-639` | SDL desktop-GL context | Android EGL backend (compat first), glad via `eglGetProcAddress` |
| 14 | `rts/builds/legacy/CMakeLists.txt:34,70-89` | desktop OpenGL, Fontconfig, X11 | Android branch: bundled Mesa EGL/GL, Android deps, no X11 |
| 15 | `rts/builds/headless/CMakeLists.txt` | `find_package(OpenGL 3.0 REQUIRED)` | Android: EGL/GLES is acceptable to CMake; keep no desktop-GL link |
| 16 | `rts/System/Input/*`, `rts/aGui/*`, `rts/Rml/*` | mouse/keyboard only | Touch control scheme (product-level) |

---

## 5. Graphics architecture recommendation

See `research/android/ANDROID_GRAPHICS_BACKEND_EVALUATION.md`.

- **Zink is blocked on the stock driver. [corrected]** The Poco X7 Pro's Mali-G720
  MC7 reports `fillModeNonSolid=0`, `alphaToOne=0`, `shaderClipDistance=0`
  (independently re-verified via `adb shell cmd gpu vkjson`). Mesa's Zink
  documentation lists all three as required even for GL 2.1 support. BAR uses
  `glPolygonMode` (36 hits) and `glClipPlane` (27), which map to two of them.
- **Primary direction: GLES 3.2 compatibility layer** over the native Mali GLES
  driver, with a bounded legacy shim documented in the evaluation:
  `CVertexArray` on VBOs, matrix/attribute shadow state (extend the existing
  `GL::State`/`SubState` and `GLMatrixStateTracker`), immediate-mode collector,
  display-list recorder, shader translation (23 programs), and the 150-function
  Lua GL surface (58 deprecated).
- **Audited BAR GL requirements [verified]:** enforced startup minimum is the
  configured context version (default 3.0, `GlobalRendering.cpp:61-62`) plus
  GLSL 2.0; six legacy ARB extensions are required in compat mode
  (`multitexture`, `texture_env_combine`, `texture_compression`,
  `texture_float`, `texture_non_power_of_two`, `framebuffer_object`); GL4 is
  optional (`haveGL4`, `GlobalRendering.cpp:1156-1160`); shaders use up to
  GLSL 1.50, so a 3.2+ compat context is the practical floor; pervasive
  immediate-mode/matrix-stack use (178 `glMatrixMode`, 112 `glPushMatrix`,
  46 `glBegin`, etc.). **[corrected]** GL 3.2 is a geometry-probe guard
  (`GlobalRendering.cpp:960`), not a startup floor.
- **Do not copy the macOS Metal presentation pipeline.** Reuse only the
  architecture (platform seam, EGL bootstrap, present-cost lesson).
- **Alternatives researched and rejected:** PanVK/Panfrost supports the G720 on
  Linux but needs the panfrost kernel driver (unavailable in-app); gl4es covers
  GL 2.x only (no MRT FBO, crude shader conversion); ANGLE is GLES-only.
- **Validation gates:** device EGL surface destroy/recreate, all 23 shaders
  compiled under GLES 3.20, compatibility-layer unit parity against an
  llvmpipe reference, then menu and skirmish rendering with measured frame
  times.

---

## 6. Dependency compatibility (summary)

Full matrix in `research/android/ANDROID_DEPENDENCY_MATRIX.md`.

- **Corrected:** `NO_SOUND=ON` removes OpenAL/Ogg/Vorbis
  (`rts/System/Sound/CMakeLists.txt:18-22,26`).
- **Configure vs link vs runtime are distinct:** headless configures with
  SDL2 headers, DevIL, FreeType, Zlib, OpenGL (Android EGL/GLES via CMake),
  pr-downloader; it links no audio; it needs no GPU at runtime.
- **Hard removals:** X11/Xcursor (GUI), GLX sources, libunwind + lzma.
- **Must cross-build:** SDL2, DevIL, Fontconfig, FreeType, EXPAT, OpenAL (if
  sound), Ogg/Vorbis, Zlib, lzma, pr-downloader deps, Mesa (graphics).
- **Already portable:** vendored Lua 5.1.4, fmt, gflags, simdjson (ARM64 impl),
  assimp, RmlUi, lunasvg, fastgltf, cereal, entt, nowide, sse2neon, streflop,
  xxhash, squish.
- **Licensing:** GPL-2.0-or-later project; LGPL deps need dynamic linking or
  compliance. BAR content is not redistributable in the APK.

---

## 7. Device feasibility (summary)

Full analysis in `research/android/ANDROID_DEVICE_FEASIBILITY.md`.

- Dimensity 8400-Ultra (1+3+4 A725/A520) + Mali-G720 MC7, Vulkan 1.3+, GLES 3.2
  **[vendor]**.
- No desktop GL; Zink required. Thermal, memory and 16 KB page behavior are
  device-dependent.
- No hard CPU pinning by default; let Android EAS schedule.

---

## 8. Critical implementation blockers (ordered)

1. Android platform separation (X11/GLX/libunwind/lzma removals).
2. Android dependency cross-builds (SDL2, DevIL, FreeType, EXPAT, Fontconfig,
   zlib).
3. Headless still needing DevIL/SDL2 headers/FreeType/OpenGL CMake package.
4. SDL Android lifecycle + `SDL_main`/JNI integration.
5. Desktop-GL context on Android (Mesa Zink + EGL).
6. Mali Vulkan capability proof for Zink.
7. Touch input UI.
8. App storage/scoped-storage integration and logcat logging.
9. Audio backend/lifecycle (after headless).

---

## 9. Recommended implementation sequence

1. **Upstream-first branch:** create `android/arm64` from reviewed upstream
   `c0406e7479`; keep `main` untouched.
2. **Transplant set** (rebased, individually reviewed): `8a041014a2` (hunk-by-
   hunk review), `92085c2165`, `329cf9f974`, `e34e563829`, `f5096c79aa`,
   `90452b7178`; optional `1818272882`, `915127907e`.
3. **Android platform layer** (`Platform/Android`) + CMake `ANDROID` branch +
   glad/glx fixes + libunwind removal.
4. **Android dependency builds** + manifest.
5. **CI milestone:** NDK/Ninja `engine-headless` cross-build via GitHub Actions
   (16 KB page alignment, `llvm-readelf`), then a device run via `adb`.
6. **SDL/JNI minimal Activity** with EGL context probe.
7. **Zink graphics bring-up** (menu → skirmish).
8. **Input/storage/audio**, then APK packaging.
9. **Determinism + multiplayer validation.**

---

## 10. Exact commits worth selectively integrating

| Order | Commit | Reason | Conflict risk |
|---|---|---|---|
| 1 | `8a041014a2` | Sync-critical UB fix, partially still upstream-absent; **review each hunk** | Medium (upstream files changed) |
| 2 | `92085c2165` | Geometry-shader capability guard | Medium (GlobalRendering) |
| 3 | `329cf9f974` | Shader re-link correctness | Low |
| 4 | `e34e563829` | Perf on translation layers | Low |
| 5 | `f5096c79aa` | Zink correctness | Low |
| 6 | `90452b7178` | Shutdown crash | Low |
| 7 | `1818272882` | Core-profile fallback only | Low |
| 8 | `915127907e` | Fail loudly on software GL | Low |

**Do not integrate:** macOS/Metal presentation family, `a8901cafac` (LTO, macOS),
`0d47dae897` (mac QoS), `6ae1d61744` (mac hypot), and the already-upstream
`4eb5e95b02`, `de69361239`, `46fd050770`.

---

## 11. First build milestone review (Codex proposal)

**Proposed:** NDK + Ninja cross-compilation of `engine-headless` for
`arm64-v8a` via GitHub Actions.

**Verdict: correct target, insufficient definition.** As written it cannot
configure on Android without platform separation and dependency builds.

**Recommended smallest meaningful first build:**
- Branch from upstream `c0406e7479` + transplant set + Android platform branch.
- CMake: NDK toolchain, `ANDROID_ABI=arm64-v8a`, pinned `ANDROID_PLATFORM`,
  Ninja, 16 KB page support, `-DNO_SOUND=ON -DAI_TYPES=NONE -DTRACY_ENABLE=OFF
  -DUSE_MIMALLOC=OFF`.
- Dependencies: Android SDL2 headers, Android DevIL (or documented stub),
  FreeType, zlib; exclude libunwind/lzma and X11/GLX.
- Validate: configure log; Ninja link success; `llvm-readelf -h/-d/-lW` shows
  ELF64 AArch64, 16 KB alignment and only Android/Bionic `DT_NEEDED`; no host
  paths in the link line.
- Runtime: push to device, bounded headless start (VFS init + Lua bootstrap +
  exit), logcat capture. If no device runner exists, report "cross-built,
  runtime unverified".

---

## 12. Fact classification (summary)

**Verified facts**
- Upstream `c0406e7479` contains ARM64/streflop/NEON determinism work; pins
  match the fork.
- Android selects desktop-Linux platform sources via `UNIX`.
- X11/GLX/libunwind/execinfo are hard blockers.
- `NO_SOUND=ON` removes the audio stack.
- BAR's enforced minimum is the configured context version (default 3.0) +
  GLSL 2.0, requires six legacy ARB extensions in compat mode, has optional GL4
  paths, and uses GLSL up to 1.50 (practical 3.2 floor); legacy immediate-mode
  usage is pervasive.
- There is no Vulkan renderer in the engine.

**Corrected findings**
- "Headless is dependency-free" → false; it is audio-free with `NO_SOUND=ON`
  but needs other deps.
- "OpenGL 3.0 CMake requirement blocks Android" → the version is not enforced;
  EGL/GLES satisfy it; the GUI link of `OpenGL::GL` is the real issue.
- "Mali Vulkan 1.3 ⇒ Zink works" → **measured false for the stock driver**:
  `fillModeNonSolid`, `alphaToOne`, `shaderClipDistance` are absent, below
  Zink's documented GL 2.1 minimum. Zink is now a patched-driver research track,
  not the plan of record; GLES 3.2 compatibility is the viable direction.
- "GL 3.2 is the hard floor" → it is the geometry-probe guard; the enforced
  minimum is the configured context version (default 3.0) + GLSL 2.0.

**Unproven hypotheses**
- A GLES compatibility layer can reproduce BAR rendering with acceptable
  fidelity and performance.
- Patched Zink could emulate the missing Mali features correctly.
- Sustained RTS performance is acceptable on the device.
- Touch UI can be made playable without engine-level input rework.
- Affinity pinning hurts more than it helps on this SoC.

**Device-dependent uncertainties**
- Real GLES/Zink performance on Mali-G720.
- Whether every BAR feature (clip planes, line width, logic op) has a faithful
  GLES mapping.
- Thermal/memory limits.
- 16 KB page support at runtime (NDK r28+ is aligned by default [docs]).

---

## 13. Decisions requiring reconciliation with Codex

1. Branch root: upstream `c0406e7479` (recommended per the agreed upstream-first
   strategy) vs the fork baseline (where my worktree currently sits by
   instruction).
2. Minimum Android API level and STL policy (`c++_shared` vs `c++_static`).
3. Graphics plan of record: GLES 3.2 compatibility layer (recommended) vs a
   patched-Zink research track; EGL window surface vs pbuffer present model.
4. How much DevIL/Fontconfig to port vs stub for the first headless build.
5. Whether AI libraries are built in phase 1 (`AI_TYPES=NONE` recommended).

---

## 14. Post-audit progress on `android/arm64` (external evidence, 2026-12-13)

Codex's implementation branch is rooted at upstream `c0406e7479` (49 commits
ahead) and has advanced beyond this audit's text:

- **Headless milestone achieved.** GitHub Actions run `49073510385` built
  `engine-headless` for `arm64-v8a` (all 1317 Ninja actions), verified the ELF
  (ELF64 AArch64 PIE, interpreter `/system/bin/linker64`, only Bionic/system
  `DT_NEEDED`: `libm, libdl, libz, libandroid, libc`), and uploaded the artifact.
  The binary ran on the Poco X7 Pro with exit code 0.
- **SDL/EGL probe verified.** An SDLActivity APK created a GLES 3.2 context on
  the device, rendered, and survived pause/resume (`context_usable=1`).
- These confirm the headless sequence in §9 and the runtime validation rule;
  they do not exercise graphics, input, audio, content or gameplay.

My independent contribution remains the source-level scope for the next
graphics decision (see the evaluation document).
