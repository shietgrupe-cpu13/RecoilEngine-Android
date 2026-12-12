# Android Audit Review (independent verification of Codex's audit)

**Author:** Savant (independent investigation)
**Worktree:** `E:\BAR-SAVANT`, branch `research/android-port-audit`
**Fork baseline:** `a49a8ecc5265c4dd3f8d0016d90b32e81e22c73b`
**Official upstream reference:** `beyond-all-reason/RecoilEngine` master
`c0406e7479274274e93872d798e12c84a6dc339c` (local ref, dated 2026-12-10)
**Merge base:** `9bec68d3e3e814fe8ead272bddb59e2093af2afc`
**Divergence:** 117 fork-only commits, 231 upstream-only commits

> Verification tags: **[verified]** (checked in source/git here),
> **[upstream]** (checked against the local upstream/master ref),
> **[docs]**, **[needs verification]** (must be confirmed in the build/device).

---

## 0. Executive summary

Codex's core conclusions are correct: the fork is not a clean patch stack over
current upstream; a wholesale merge is wrong; Android must be a first-class
platform rather than "Linux"; and the first milestone should be an
NDK/Ninja/GitHub-Actions cross-build of `engine-headless`. My independent audit
adds three corrections/refinements:

1. **Upstream already contains the ARM64/NEON/streflop determinism foundation.**
   The "ARM64 improvements" we might transplant are largely already in upstream
   master (PRs #2819, #2886, #2921, #3075). The fork and upstream even point at
   the *same* streflop and sse2neon submodule commits. Selective integration
   should focus on a small set of portable engine fixes, not on ARM64 plumbing.
2. **`engine-headless` is not dependency-light.** It still requires an OpenGL
   package, DevIL, SDL2 headers, pr-downloader, RmlUi, lunasvg and Zlib, and on
   Android it would inherit X11, GLX, libunwind and lzma through the Linux
   branch. The first milestone needs Android dependency builds *and* platform
   separation, not just a toolchain file.
3. **The graphics decision is Zink-or-nothing for a first port.** There is no
   Vulkan renderer in the engine; a GLES rewrite is a renderer rewrite. Mali's
   Vulkan driver capability is the single biggest technical unknown and should
   be probed on-device before committing to the graphics milestone.

---

## 1. Findings confirming Codex's audit

| Codex statement | My verification |
|---|---|
| Fork is 117 ahead / upstream 231 ahead of merge base | **[verified]** `rev-list --count` |
| Not a clean patch stack; do not merge/rebase wholesale | **[verified]** fork-only commits are mostly macOS port/packaging/docs plus cherry-picked upstream fixes |
| Latest upstream master is the right development baseline | **[verified]** upstream contains newer fixes and the ARM64 foundation |
| Preserve `main` (Apple Silicon) as recovery baseline | Agreed; worktree created on a new branch from the same baseline |
| Engine requires C++23, CMake 3.27+ | **[verified]** root `CMakeLists.txt:1-5` |
| SDL2 via project FindSDL2 module | **[verified]** `rts/build/cmake/FindSDL2.cmake` |
| ARM64 + SSE2NEON + streflop determinism contract | **[verified]** upstream `CMakeLists.txt:439-460`, `rts/build/cmake/TestCXXFlags.cmake:71-80` |
| CI supports amd64/arm64 Linux and amd64 Windows, not Android | **[verified]** `.github/workflows/engine-build.yml` matrix |
| Linux platform code is precedent, not Android equivalence | **[verified]** X11/GLX/libunwind dependencies |
| Headless target likely avoids SDL/GPU path but dependency graph must prove it | **[verified]** it does *not* avoid them: headless CMake still requires OpenGL and links DevIL/pr-downloader/RmlUi/lunasvg |
| Runtime dirs must use app storage; logging to logcat; libs from APK dirs | **[verified]** `Platform/Misc.cpp:112-121`, `DataDirLocater.cpp`, `Log/ConsoleSink.cpp` |

---

## 2. Findings contradicting or correcting Codex's audit

1. **"ARM64 improvements to transplant" is mostly a solved problem upstream.**
   Codex's roadmap says to triage fork-only engine changes for portable ARM64
   candidates. The evidence: upstream already merged `5ed2647d2d` (#2819,
   deterministic ARM64 FP), `74e145c707` (#2886, ARM64/NEON + streflop
   submodule), `98f6be2096` (arm64 CI), `e457c0042f` (#2921, multi-platform sync
   testing), and `7104ab1f76` (#3075, float-to-short arm64/x86 desync).
   `git ls-tree` shows fork and upstream both pin streflop `570f86fb` and
   sse2neon `8721e979`. So the ARM64 work is **not** something to port from the
   fork; the fork's remaining ARM64-relevant commits are a handful of general
   engine fixes (§3).
2. **`engine-headless` is not a safe "no graphics/no audio" starting point
   without stubs.** `rts/builds/headless/CMakeLists.txt` calls
   `find_package(OpenGL 3.0 REQUIRED)` and links `pr-downloader`, `RmlUi`,
   `lunasvg`, `${engineCommonLibraries}` (DevIL, Zlib, 7zip, Lua, assimp…).
   `NO_SOUND` is defined, but SDL2 headers are still required by
   `headlessStubs`. The milestone must be defined as "headless *after* Android
   platform separation and Android dependency builds", not "just configure
   headless".
3. **The first-milestone acceptance must include running on a device or be
   explicitly marked unverified.** Codex already says this; I emphasize it
   because cross-compilation alone proves nothing about Bionic runtime behavior
   (dlopen namespaces, `/proc`, sysfs, storage).
4. **`SCHED_BATCH` and `execinfo`/`libunwind` are concrete compile blockers Codex
   listed generically.** Exact locations are in §4.

---

## 3. Upstream ARM64 integration findings

### 3.1 Already upstream (do not duplicate)

| Upstream commit | Subject | Relevance |
|---|---|---|
| `5ed2647d2d` | Add ARM64 platform support with deterministic floating-point (#2819) | FPCR DN=1/FZ=0/RNE contract |
| `74e145c707` | Add ARM64/NEON platform support with streflop as submodule (#2886) | streflop + sse2neon wiring |
| `98f6be2096` | Add building of linux-arm64 target in CI (#2885) | arm64 CI precedent |
| `e457c0042f` | Multi-platform sync testing (#2921) | x86 vs NEON determinism gate |
| `7104ab1f76` | Sim/COB: avoid UB in float-to-short angle casts (#3075) | Same bug class as the fork sweep |
| `37e13b5986` | Add `Platform.architecture` (#2825) | Lua platform reporting |

**[verified]** Upstream `CMakeLists.txt:451-460` already defines `SSE2NEON` and
warns against `SSE2NEON_PRECISE_*`; `rts/build/cmake/TestCXXFlags.cmake:71-80`
already adds `-ffp-contract=off` on ARM64.
**[verified]** `git ls-tree` streflop/sse2neon pins are identical fork vs upstream.

### 3.2 Fork-only changes missing upstream and worth transplanting

All rows below were checked by content against upstream/master in this
worktree. "Not upstream" means the change is absent from `c0406e7479`.

| Fork commit | Subject | Files | Upstream equivalent | Portable | Priority | Notes |
|---|---|---|---|---|---|---|
| `8a041014a2` | fix(sync): float→short UB sweep | `LuaSyncedMoveCtrl.cpp`, `LuaSyncedRead.cpp`, `GroundMoveType.cpp`, `HoverAirMoveType.cpp`, `IPathController.cpp` | Partial (#3075, #3342 fixed other sites) | Yes | **Required** | Upstream still has `(short)float` at e.g. `LuaSyncedMoveCtrl.cpp:466`, `HoverAirMoveType.cpp:674-676`, `IPathController.cpp:57-59`. Sync/UB class. Rebase hunks. |
| `329cf9f974` | fix(gl): restore uniforms before validating re-linked program | `Rendering/Shaders/Shader.cpp` | No | Yes | Beneficial (required on drivers that re-link) | Prevents a permanent invalid-program state; very relevant when Zink/Mali re-links SMF shaders. |
| `92085c2165` | probe geometry-shader stage; refuse GS when dead | `LuaShaders.cpp`, `GlobalRendering.cpp/.h` | No | Yes | **Required if** Mali Vulkan lacks `geometryShader` | Upstream has no `supportGeometryShader` field **[verified]**. |
| `e34e563829` | LuaVAO: primitive restart only for strip/loop/fan | `LuaVAOImpl.cpp` | No | Yes | Beneficial (perf) | Upstream enables `GL_PRIMITIVE_RESTART` unconditionally **[verified]** `LuaVAOImpl.cpp:432,539`. Zink pays for it. |
| `f5096c79aa` | gl.Rect honors polygon mode on quad-lowering drivers | `LuaOpenGL.cpp` | No | Yes | Beneficial | Low risk; improves Zink correctness. |
| `90452b7178` | don't terminate on joinable ext threads at fatal exit | `Threading/ThreadPool.cpp` | No | Yes | Beneficial | `std::terminate` on a joinable thread is platform-independent; Android would hit the same. |
| `1818272882` | skip legacy ARB name check on core profiles | `GlobalRendering.cpp` | No | Yes | Optional | Only matters if we fall back to a core context. |
| `915127907e` | fail loudly when GL falls back to software | `GlobalRendering.cpp` | No | Yes | Beneficial | Same failure mode on Android (silent swiftshader/llvmpipe). |
| `4d2977e7a8` | EdgeMoveWidth=0 disables edge scrolling | camera code | No (verify) | Yes | Optional | General bug fix. |
| `a8901cafac` | keep streflop native (`-fno-lto`) under ThinLTO | `rts/lib/CMakeLists.txt` | No | Conditional | Optional | Apply only if Android builds use LTO; the determinism rationale is sound. |

### 3.3 Fork-only changes that must stay excluded (macOS-specific)

`bcff0aa9d2`, `77f3e44f9d`, `40b383b431`, `f8d551888d`, `c2c4616e56`,
`8b445660bf`, `51332d7186`, `89aa5f96dd`, `99cf5ba2ce`, `20c4307b0b`,
`0d47dae897`, `1a79856693`, `a1b5f573df`, `f53785f4ac`, `35153cbb47`,
`2c32206212`, `f0d789bc51`, `d75d8bc223`, `d4f2459ce4`, `e5dc1ba5b8`,
`7af944285c`, `ffa866b36d`, `8d5353e8ea`, `f512e2b428`, `6ae1d61744`, and the
Metal present family. They either use Metal/AppKit/CAMetalLayer/IOSurface or
macOS-only SDL behavior.

> `51332d7186` is macOS-only in its hunk (pbuffer FBO). If the Android backend uses a
> pbuffer instead of an EGL window surface, the same viewport-vs-FBO principle applies
> and should be reimplemented in `AndroidPresentBackend`, not transplanted.

### 3.4 Already handled independently upstream (do not port)

- `4eb5e95b02` (`views::enumerate` for libc++): upstream `RangesCompat.h`
  already has its own `__cpp_lib_ranges_enumerate` fallback **[verified]**.
- `de69361239` (#3176) and `46fd050770` (#3167): upstream has
  `10819d872d` and `4f036c530e` for the same PRs **[verified]**.

---

## 4. Android-specific source modifications (exact locations)

| # | File / line | Problem | Required change |
|---|---|---|---|
| 1 | `rts/System/CMakeLists.txt:135-141` | Linux X11 `WindowManagerHelper.cpp` selected when `UNIX` | Add `ANDROID` branch before `UNIX`; use `Platform/Android/*` |
| 2 | `rts/System/CMakeLists.txt:164-169` | Linux threading sources selected | Android set: reuse futex/thread support only if NDK headers allow; add Android crash handler |
| 3 | `rts/lib/glad/CMakeLists.txt` | `glad_glx.c` built when `UNIX AND NOT APPLE` | Exclude on `ANDROID` |
| 4 | `rts/Rendering/GL/glxHandler.cpp:3-5` | GLX include/guard | Add `&& !defined(__ANDROID__)` |
| 5 | `rts/CMakeLists.txt:113-119` | Requires libunwind + lzma on non-Apple UNIX | Exclude Android; replace crash handler |
| 6 | `rts/System/Platform/Linux/CrashHandler.cpp:17,21` | `execinfo.h`, `libunwind.h` | New `Platform/Android/CrashHandler.cpp` |
| 7 | `rts/System/Platform/Threading.cpp:394` | `SCHED_BATCH` | Guard `#ifdef SCHED_BATCH`; ignore failure |
| 8 | `rts/System/Platform/Misc.cpp:112-121` | `getpwuid` home dir | Android branch returning app data dir |
| 9 | `rts/System/FileSystem/DataDirLocater.cpp:319-353` | XDG/home/`/etc/spring` paths | Android branch: app-internal dirs + optional user content dir |
| 10 | `rts/System/Log/ConsoleSink.cpp:43,58` | stdout logging | Add logcat sink (`__android_log_print`) |
| 11 | `rts/System/Platform/Linux/MessageBox.cpp:80,92` | zenity/kdialog | Android MessageBox via SDL or logcat |
| 12 | `rts/System/Main.cpp:83` | plain `main()` | Android `SDL_main` glue / JNI entry |
| 13 | `rts/Rendering/GlobalRendering.cpp:494-639` | SDL desktop-GL context | Android EGL backend (compat first), glad via `eglGetProcAddress` |
| 14 | `rts/builds/legacy/CMakeLists.txt:34,70-89` | desktop OpenGL, Fontconfig, X11 | Android branch: bundled Mesa EGL/GL, Android-built deps, no X11 |
| 15 | `rts/builds/headless/CMakeLists.txt` | `find_package(OpenGL 3.0 REQUIRED)` | Android: GLES/EGL or stub; keep headless free of desktop GL |
| 16 | `rts/System/Input/*`, `rts/aGui/*`, `rts/Rml/*` | mouse/keyboard only | Touch control scheme (product-level) |

---

## 5. Graphics architecture recommendation

- **Primary: Mesa Zink on Android → Mali Vulkan.** It is the only option that
  preserves BAR's desktop-GL surface without a renderer rewrite. Reuse the
  *architecture* of `MacPresentBackend` (EGL bootstrap, compat-first context,
  `eglGetProcAddress` → glad), not its Metal code.
- **Fallback: Zink core profile + the fork's core-profile GL fixes** if compat is
  refused. Document the reduced Lua GL surface.
- **Reject for the first port:** native Vulkan renderer (none exists in the
  engine), GLES rewrite (shrinks the API and requires rewriting BAR-facing GL),
  ANGLE (GLES only).
- **Decisive unknown:** Mali-G720 Vulkan extension/feature coverage and Zink
  compatibility-profile correctness. Probe on-device before scheduling the
  graphics milestone.

---

## 6. Dependency compatibility (summary)

Full matrix in `research/android/ANDROID_DEPENDENCY_MATRIX.md`. Highlights:

- Must cross-build for Android: SDL2, DevIL, Fontconfig, FreeType, EXPAT,
  OpenAL Soft, Ogg/Vorbis, Zlib, lzma, pr-downloader's curl/openssl, and Mesa
  (Zink + Android WSI).
- Must remove/replace: X11/Xcursor, libunwind, GLX.
- Already fine once cross-compiled: vendored Lua 5.1.4, fmt, gflags,
  simdjson (ARM64 impl auto-selected), assimp, RmlUi, lunasvg, fastgltf,
  cereal, entt, nowide, sse2neon, streflop, xxhash, squish.
- Licensing: GPL-2.0-or-later project; LGPL deps (DevIL, OpenAL, libunwind if
  bundled) need dynamic linking or LGPL compliance. BAR content is not
  redistributable in the APK.

---

## 7. Device feasibility (summary)

Full analysis in `research/android/ANDROID_DEVICE_FEASIBILITY.md`:

- Dimensity 8400-Ultra (1+3+4 A725/A520) + Mali-G720 MC7, Vulkan 1.3+, GLES 3.2
  **[vendor]**.
- No desktop GL: Zink required.
- Thermal and sustained-performance limits are real; no numbers are claimed
  without device measurement.
- Recommended default: no hard CPU pinning; let Android EAS schedule.
- Memory pressure and Android LMK are the main non-GPU risks.

---

## 8. Critical implementation blockers (ordered)

1. Android platform separation (X11/GLX/libunwind/lzma removals).
2. Android dependency cross-builds (SDL2, DevIL, FreeType, EXPAT, Fontconfig, zlib).
3. Headless target still requiring desktop OpenGL/DevIL/SDL headers.
4. SDL Android lifecycle + `SDL_main`/JNI integration.
5. Desktop-GL context on Android (Mesa Zink + EGL).
6. Mali Vulkan capability proof (Zink features).
7. Touch input UI.
8. App storage/scoped-storage integration and logcat logging.
9. Audio backend/lifecycle (after headless).

---

## 9. Recommended implementation sequence

1. **Upstream-first branch**: create `android/arm64` from reviewed upstream
   master; keep `main` untouched.
2. **Transplant set** (rebased, individually reviewed): `8a041014a2`,
   `329cf9f974`, `92085c2165`, `e34e563829`, `f5096c79aa`, `90452b7178`,
   optional `1818272882`, `915127907e`, `a8901cafac` (if LTO).
3. **Android platform layer** (`Platform/Android`) + CMake `ANDROID` branch +
   glad/glx fixes + libunwind removal.
4. **Android dependency builds** and a documented manifest.
5. **CI milestone**: NDK/Ninja `engine-headless` cross-build via GitHub Actions;
   verify ELF64 AArch64 and DT_NEEDED; then run on device via `adb`.
6. **SDL/JNI minimal Activity** with EGL context probe.
7. **Zink graphics bring-up** (menu → skirmish).
8. **Input/storage/audio**, then APK packaging.
9. **Determinism + multiplayer validation**.

---

## 10. Exact commits worth selectively integrating

**Integrate (in this order, after rebase onto upstream master):**

| Order | Commit | Reason | Conflict risk |
|---|---|---|---|
| 1 | `8a041014a2` | Sync-critical UB fix, still absent upstream | Medium (upstream files changed) |
| 2 | `329cf9f974` | Shader re-link correctness (Zink/Mali) | Low |
| 3 | `92085c2165` | Geometry-shader capability guard | Medium (touches GlobalRendering) |
| 4 | `e34e563829` | Perf on translation layers | Low |
| 5 | `f5096c79aa` | Zink correctness | Low |
| 6 | `90452b7178` | Shutdown crash | Low |
| 7 | `1818272882` | Core-profile fallback only | Low |
| 8 | `915127907e` | Fail loudly on software GL | Low |
| 9 | `a8901cafac` | Only if LTO is enabled | Low |

**Do not integrate:** all macOS/Metal/AppKit/CAMetalLayer/IOSurface commits,
`51332d7186` (mac pbuffer), `8b445660bf` (mac EGL code; reuse the *idea*),
`0d47dae897` (mac QoS), `6ae1d61744` (mac hypot shim), and the already-upstream
`4eb5e95b02`, `de69361239`, `46fd050770`.

---

## 11. First build milestone review (Codex proposal)

**Proposed:** NDK + Ninja cross-compilation of `engine-headless` for
`arm64-v8a` via GitHub Actions.

**Verdict: correct target, insufficient definition.** It is the smallest target
that avoids window creation, GL context creation and audio, but as written it
cannot configure on Android without the platform separation and dependency
builds above.

**Recommended smallest meaningful first build:**
- Branch from upstream master + transplant set + Android platform branch.
- CMake: NDK toolchain, `ANDROID_ABI=arm64-v8a`, pinned `ANDROID_PLATFORM`,
  Ninja, `-DNO_SOUND=ON -DAI_TYPES=NONE -DTRACY_ENABLE=OFF -DUSE_MIMALLOC=OFF`.
- Dependencies: Android SDL2 (headers only for headless), Android DevIL (or a
  documented stub), FreeType/EXPAT/Fontconfig or a headless text stub, zlib.
- Validate: configure log; Ninja link success; `llvm-readelf -h/-d` shows
  ELF64 AArch64 and only Android/Bionic DT_NEEDED entries; no host paths in
  the link line.
- Runtime: push to device and run a bounded headless start (VFS init + Lua
  bootstrap + exit), capturing logcat. If no device runner is available,
  report "cross-built, runtime unverified" and nothing more.

---

## 12. Decisions requiring reconciliation with Codex

1. Whether the Android branch is rooted at **upstream master** (my strong
   recommendation, per the stated upstream-first strategy) or at the fork
   baseline (the current worktree is at the fork baseline by instruction).
2. Minimum Android API level and STL policy (`c++_shared` vs `c++_static`).
3. Whether the first graphics milestone uses an **EGL window surface** or the
   macOS-style **pbuffer + present**; this determines whether `51332d7186`'s
   principle is needed.
4. How much of DevIL/Fontconfig to port versus stub for the headless milestone.
5. Whether AI libraries are built for Android in phase 1 (`AI_TYPES=NONE`
   recommended).
