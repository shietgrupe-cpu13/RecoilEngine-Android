# Android Port Roadmap

## Current implementation state

- Foundation: official upstream `c0406e7479274274e93872d798e12c84a6dc339c` on branch `android/arm64` in `E:\BAR-ANDROID`.
- Apple Silicon baseline remains on `E:\BAR` `main` at `a49a8ecc52`.
- Initial Android source selection distinguishes `ANDROID` from desktop `UNIX`; it selects Linux threading primitives and shared-object loading while excluding desktop crash and window helpers.
- Headless Android skips OpenGL package discovery; glad avoids compiling its GLX loader; Android skips generic libunwind linkage.
- A manually dispatchable/PR GitHub Actions workflow uses NDK r28, Ninja, arm64-v8a, ccache, NO_SOUND and checks ELF architecture/dependencies.

## Milestones

1. **NDK headless artifact:** resolve real configure/compile/link failures, verify Android ELF and dependencies, runtime smoke test with Android runner/device.
2. **Platform hardening:** replace placeholder Android crash reporting with logcat/NDK unwind, validate Bionic filesystem paths, thread topology/scheduling and dynamic library loading.
3. **SDL/EGL proof:** Android activity lifecycle and native window, establish EGL context; evaluate Zink against actual Mali capabilities. No graphics implementation is claimed yet.
4. **APK and playable game:** touch controls, storage/data directory, audio, packaging; validate BAR content separately from engine binaries, then simulation sync and multiplayer gates.

Never change deterministic simulation behavior for performance. Existing upstream ARM64/NEON/streflop foundation is retained without duplicate transplantation.

## Update — Android scheduler policy

Added an Android topology implementation with `THREAD_PIN_POLICY_NONE` and neutral masks; Android affinity calls in `Threading.cpp` are no-ops so Android EAS chooses cores. Savant reviewed these source changes and found no determinism/simulation impact. This remains uncompiled pending GitHub Actions.

The headless CI now explicitly enables only the headless engine variant, avoiding configuration of the default desktop legacy target and its GLX dependency. vcpkg dependency and CMake discovery have reached that point; the next gate is actual headless target compilation.

The headless-only CI now reaches compilation. Its first compiler blocker is a libc++ incomplete-type destructor error in the pinned RmlUi submodule. A CI-only patch mirrors the upstream out-of-line destructor fix after checking the exact RmlUi revision; the submodule itself is not advanced. The next gate is verifying patch application and continuing the engine compile.

## Update — 2026-12-13 sol2 Android compile blocker

CI runs `49051857912` and `49053859750` confirmed that sol2 3.2.3's static member-variable callback function address conversion fails under the Android NDK Clang toolchain. The second run reached 859/1315 compile actions, beyond the first binding workaround, then exposed the same failure for `Rml::Vector2i` fields. A generic workaround in `rts/lib/sol2/sol.hpp` routes both affected member-variable callback cases through noncapturing `lua_CFunction` lambdas, keeping the original call specialization and upvalue layout. Savant reviewed the thunk's template legality and behavior. Run `49055659084` passed this sol2 failure and exposed an unconditional X11 header dependency in `SpringApp.cpp`. Android SDL does not use Xlib; commit `d8e5b4f5c1489a57830d3ca96edbcd99333a59ab` excludes Xlib and `XInitThreads()` on Android while retaining Linux/OpenBSD behavior. Run `49057444511` then exposed Bionic's missing `wordexp.h`. Commit `72748d2e7da83b718a7710ed51d37084ee155cea` adds an Android-only bounded path expander and preserves desktop wordexp. Run `49059931619` passed that source and exposed invalid `LOG_L` macro usage in the Android crash handler. Commit `4f4f514ae34822aa676bf3f988e67e752250d6fa` changes those runtime integer-level messages to `LOG_I`; Savant confirmed the fix. Run `49061575074` passed that and exposed Bionic's missing `getcontext()`. Commit `f82eb5916ecaa8d2d4960b400ad2c09171b2b2b2` copies the interrupted `ucontext_t` supplied by the signal handler on Android, leaving desktop Linux unchanged. Savant reviewed the context lifetime. Run `49063291866` is validating; native link and ELF verification remain pending.

The initial RmlUi patch application used zero-context git hunks and CI showed they landed at EOF. This was replaced by a SHA-guarded exact-anchor Python patch script. Local source inspection verified intended insertion points; CI compile remains the validation gate.


Current milestone remains the CI-built Android ARM64 headless executable. The latest link attempt exposed missing static dependencies from FreeType/TIFF and Android platform helper definitions. The next patch supplies those dependency archives and Android-specific helper implementations together. ELF inspection and Android runtime startup are still pending; graphics, input, audio, APK packaging, and device validation have not started.


The latest final-link diagnostics identified static FreeType/TIFF transitive libraries and missing Android window/message helper definitions. A combined patch now supplies these target archives and Android platform implementations. The headless artifact remains the active milestone; graphics and APK work remains deferred until artifact verification.


## Milestone 1 complete — Android ARM64 headless engine

Run 49073510385 built and uploaded the ARM64 binary at source commit 60711130902081df8fe2b1e903d257602a53be2d. The artifact passed ELF/dependency checks, independent SHA verification, and a --sync-version smoke test on the Poco X7 Pro target. Continue with the graphical application path: Android SDL lifecycle and input, EGL context creation, graphics backend compatibility, audio, APK packaging, then game-content and gameplay validation. These later milestones have not been implemented or tested.

## Graphics update — 2026-12-13

Direct device inspection on the connected Poco X7 Pro (2412DPC0AG) records
Android SDK 37, Android's GLES capability property corresponding to 3.2, and a
Mali-G720 MC7 Vulkan driver. The driver's reported Vulkan features omit
`fillModeNonSolid`, `alphaToOne`, and `shaderClipDistance`, which Mesa documents
as required for Zink's minimum OpenGL 2.1 level. The stock driver is therefore
not a supported Zink basis on current evidence. The next concrete step is an
SDL Android Activity/EGL probe APK built by Actions and run on the Poco; it must
capture the actual GL context and exercise surface lifecycle. See
`ANDROID_GRAPHICS_RESEARCH.md`.

The initial probe implementation is now present under `android/sdl-probe/` and
has a dedicated Actions build. It is source-only so far: compilation, APK
installation, GLES context creation, and lifecycle behavior are unverified.
## Milestone 2a complete — SDL/EGL probe on Poco X7 Pro

Actions run `49077898755` built the arm64-v8a SDL probe APK from commit
`8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668`; artifact `16661015902` is verified
by source SHA and APK SHA-256. The APK installed and ran on Poco X7 Pro
`2412DPC0AG`; SDL created GLES 3.2 (Mali-G720 MC7), produced frames, and
returned a usable context after app background/foreground. See
`ANDROID_GRAPHICS_RESEARCH.md`. Recoil's engine renderer, surface destruction
recovery, touch, audio, content loading, APK game integration, simulation, and
multiplayer are still unimplemented or unverified. Next: map Recoil's desktop
compatibility GL use to device GLES features and establish a representative
engine rendering test.
## Renderer compatibility gap

The Poco's verified GLES 3.2 context does not satisfy Recoil's default desktop
GL compatibility path. Source search finds widespread fixed-function calls and
Lua compatibility-profile behavior. Before a graphical engine APK, classify
this API surface against GLES 3.2/extensions and prove a representative engine
frame. The stock Mali Vulkan/Zink route remains blocked by missing Vulkan
features in Zink's minimum GL profile.

## Update — GLES capability probe build

Actions run `49079333558` built source
`1a19d8c6792930f6e1bc802a4c262dd81c855cac`; it was installed on the Poco and
found no multi-draw-indirect extension. Its GLES shader diagnostic had a
leading-newline bug, so that shader result was invalid. Commit
`cce080ba404de942c33b07e5ab7349f2c1ea1b3d` fixes it, and run `49079852116`
built the corrected APK with verified source revision and SHA-256. Android
canceled its install (`INSTALL_FAILED_USER_RESTRICTED`), so device shader
results are pending. Next, run that exact artifact, then continue the GLES API
compatibility inventory; this probe still does not implement Recoil rendering.

The installed BAR files at `D:\Games\BAR\Beyond-All-Reason\data` are local
validation input only. GitHub-hosted runners cannot read that drive. The
headless CI compile and startup smoke test do not require game content.

## Build progress — 2026-12-13

The already-verified Android headless binary remains the runtime baseline. The expanded CI job now compiles the Android SDL graphical shared-library target as well. Run `49082827884` passed dependency setup and CMake configuration, then failed at compile action 1,224/1,799 on missing Fontconfig guards in `CFontTexture.cpp`. A targeted fix is under independent review and is queued for one corrective CI run. It does not use BAR data. No Android Recoil graphical artifact or APK has been verified yet.
