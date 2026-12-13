# Android Graphics Research

## Scope

This document records the first graphics-path check against the connected Poco
X7 Pro (Android model `2412DPC0AG`). The headless artifact does not exercise
SDL video, EGL, OpenGL, Vulkan presentation, or the engine renderer.

## Device observations

Captured directly from the connected device on 2026-12-13:

- Android SDK API level: 37.
- `ro.opengles.version`: `196610` (`0x00030002`, Android's GLES 3.2 capability
  value; an actual SDL context still needs to be created and queried).
- EGL vendor property: `meow`; Vulkan HAL property: `mali`.
- `cmd gpu vkjson` reports a Mali-G720 MC7, Vulkan API 1.3.278, and driver
  `v1.r49p1-03bet0.c0f33d10a97ee2595d667d16b43838fa`.
- The Vulkan device reports `VK_KHR_draw_indirect_count` and
  `VK_EXT_shader_subgroup_vote`, and reports `samplerAnisotropy` and
  `depthBiasClamp` enabled.
- `cmd gpu vkprofiles` reports Android 2021, 2022, Android 15 minimums, and
  Vulkan Profile 2025 as supported. It does not report a Zink profile; this
  command alone cannot establish Zink compatibility.

## Zink assessment

Recoil's current GL path is desktop OpenGL: `GlobalRendering.cpp` requests a
desktop GL context, initializes the desktop GLAD loader, and the default
configured minimum is a desktop GL version. `glxHandler.cpp` also selects its
GLX implementation for non-Windows, non-Apple graphical builds unless the
build is headless. The legacy CMake target unconditionally finds desktop
OpenGL and Fontconfig and finds X11 on Unix. Android therefore needs deliberate
source, CMake, context, and loader changes before it can start this renderer.

The current stock Vulkan driver is not a direct Zink solution for Recoil's
desktop GL renderer. Mesa's Zink requirements state that even its minimum
OpenGL 2.1 level needs Vulkan `logicOp`, `fillModeNonSolid`, `alphaToOne`, and
`shaderClipDistance`. The device JSON reports `logicOp=1`, but
`fillModeNonSolid=0`, `alphaToOne=0`, and `shaderClipDistance=0`. Those missing
features are below Zink's documented minimum, independent of the higher GL
4.6-only requirements. A Zink build against the unmodified vendor Vulkan
driver should not be treated as a viable route without new evidence that the
driver exposes these requirements through another supported path.

Several GL 4.6 specific Vulkan requirements are present on this device, but
that does not override the missing GL 2.1 baseline features. Nor does the
Android Vulkan profile result indicate support for Zink's profiles.

## Practical route and cost

1. **Short diagnostic milestone:** add an Android SDL graphical probe target
   that creates an Activity-backed surface, requests GLES 3.2, and records the
   actual EGL vendor, renderer, GL version, extensions, and lifecycle events.
   This proves the SDL/EGL and device-surface path, but does not make Recoil's
   desktop renderer run.
2. **Renderer compatibility decision:** use the probe plus a source inventory
   of Recoil's fixed-function/compatibility-profile calls and GL extensions to
   decide whether a GLES renderer adaptation is realistic. GLES 3.2 is not a
   drop-in replacement for desktop OpenGL 4.x compatibility; this is a broad
   renderer project and needs feature-by-feature validation.
3. **Zink only with new capability evidence:** revisit Zink if a supported
   Vulkan implementation on the target can provide the documented baseline
   features and Zink profile checks pass. Until then, avoid spending effort on
   packaging Zink for this device.

The SDL probe is built from SDL 2.30.11 at immutable commit
`fa24d868ac2f8fd558e4e914c9863411245db8fd`. Actions run `49077898755` succeeded
at source commit `8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668` and uploaded artifact
`16661015902`, `recoil-android-sdl-probe-8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668`.
The 2,279,447-byte APK SHA-256 is
`f97fafdf4bb92914a77f6f0b27a426332085842ed68559a9431ae4bd3cb92b06`; its
embedded source revision and SDL source revision match the pinned commits.
Extracted `libmain.so` is ELF64 AArch64 and links Android system libraries,
`libSDL2.so`, and `libGLESv3.so`.

Installed and launched this APK on the connected Poco X7 Pro (Android API 37,
model `2412DPC0AG`). Device logcat confirms SDL 2.30.11 created an EGL-backed
GLES context and rendered frames: vendor `ARM`, renderer `Mali-G720 MC7`,
version `OpenGL ES 3.2`, shading language `OpenGL ES GLSL ES 3.20`, with 115
extensions. After sending the app to the background and bringing it forward,
SDL delivered background/foreground events and reported
`context_usable=1` with the same GLES version. The app process remained alive.
Filtered device logs are saved beside the downloaded artifact under
`.ci-sdl-probe-run-49077898755/` in the local workspace.

This verifies SDL Android Activity startup, surface drawing, GLES context
creation, and a pause/resume context check on the target. It does not verify a
destroyed-and-recreated EGL surface, the Recoil renderer, or engine lifecycle
integration. The next gate is an inventory of desktop compatibility GL calls
and a small representative engine rendering workload.

## Sources

- Mesa Zink requirements: https://docs.mesa3d.org/drivers/zink.html
- Mesa Android build notes: https://docs.mesa3d.org/android.html
- Device outputs were obtained directly with `adb shell getprop` and
  `adb shell cmd gpu vkjson` / `vkprofiles` on the connected Poco X7 Pro.

## Initial Recoil renderer surface census

The source requests desktop GL 3.0 by default (`GLContextMajorVersion=3`,
`GLContextMinorVersion=0`) and leaves `ForceCoreContext=0`, which selects the
compatibility profile. Lua OpenGL documentation also marks calls as
compatibility-profile-only. A first text search across `rts/Rendering`,
`rts/Game`, and `rts/Lua` found 45 `glBegin` uses, 173 `glMatrixMode`, 41
`glPushAttrib`, 39 `glEnableClientState`, 35 `GL_QUADS`, and 110 `glPushMatrix`
matches. These are search-hit counts, not a complete or deduplicated runtime
inventory, but they show that the current renderer relies on a broad desktop
compatibility API surface.

The verified GLES 3.2 context is not a direct substitute for desktop GL
compatibility. The next renderer study must classify these calls, state stacks,
fixed-function matrices, texture targets, GLSL versions, and Lua-visible GL
behavior against GLES core/extensions. A compatibility path may require
emulation or replacing call sites; no renderer implementation has been chosen
or tested yet.

## Engine shader capability probe — CI build

Added diagnostic GLSL tests to the SDL/EGL probe, based on Recoil's
`CheckShaderGL4` shader shape: desktop GLSL 4.30 is a negative control, while
GLSL ES 3.20 tests explicit integer vertex attributes, an SSBO matrix array,
and inter-stage interface blocks. The probe also reports whether
`GL_EXT_multi_draw_indirect` or `GL_ARB_multi_draw_indirect` is advertised.
The extension check only inspects the extension list; it does not invoke the
draw entry point.

Actions run `49079129990` at `4747e62e8db9010ce6279f646811638a6d473301`
compiled the C++ source but failed linking because the SDL NDK make project
does not link libc++, and diagnostic strings introduced a `std::string`
dependency. The single corrective commit `1a19d8c6792930f6e1bc802a4c262dd81c855cac`
uses fixed-size GL info-log buffers. Run `49079333558` succeeded and uploaded
the arm64-v8a probe APK. Its `source-revision.txt` matches the commit, its SDL
revision is `fa24d868ac2f8fd558e4e914c9863411245db8fd`, and APK SHA-256
`c4513a17ac0786b0cc56879f5476656eff43e25f6a8702f24462b2f164f8ebc9` matches
the manifest.

APK artifact from run `49079333558` was later installed on the Poco after
removing the earlier debug-signed probe. It confirmed the device context is
GLES 3.2 and rejected desktop GLSL 4.30 as expected. The GLES feature test did
not execute correctly: its raw strings began with a newline, so the driver
rejected `#version` placement before testing features. The resulting
`gles_320_storage_buffer=0` is invalid evidence. The extension scan is
independent of that shader bug and measured
`MULTI_DRAW_INDIRECT_EXTENSION=0`. Corrected source is in commit
`cce080ba404de942c33b07e5ab7349f2c1ea1b3d`; Actions run `49079852116` built
that newer APK and its source revision and SHA-256 were verified. Installation
of this latest APK was canceled by Android with
`INSTALL_FAILED_USER_RESTRICTED`, so the corrected GLES shader result remains
pending.

## Compatibility API blockers confirmed from engine source

The current desktop renderer has two separate API paths, and GLES 3.2 cannot
be selected as a drop-in replacement for either:

- The non-GL4 compatibility path uses immediate mode, matrix stacks, attribute
  stacks, client-side arrays, and `GL_QUADS`. The source census across
  `rts/Rendering`, `rts/Game`, and `rts/Lua` counts 45 `glBegin`/`glEnd` pairs,
  173 `glMatrixMode`, 110 `glPushMatrix`, 41 `glPushAttrib`, 39
  `glEnableClientState`, and 35 `GL_QUADS` hits. GLES has none of these fixed
  function APIs or the quad primitive. A shim would need to translate state,
  matrix operations, immediate vertices, and quad topology into GLES shaders
  and buffers; Lua-exposed compatibility calls expand its surface.
- The GL4 path is gated in `GlobalRendering.cpp` by exact desktop loader flags
  for `GL_ARB_multi_draw_indirect`, `GL_ARB_uniform_buffer_object`, and
  `GL_ARB_shader_storage_buffer_object`, plus a GLSL 4.30 test shader. The
  Poco's extension scan (independent of the shader-string defect) reported
  `MULTI_DRAW_INDIRECT_EXTENSION=0`; the first diagnostic shader test also
  confirmed desktop GLSL 4.30 is rejected by the GLES compiler. The GLES 3.20
  test result from that APK is invalid because its test string had a leading
  newline before `#version`; the source correction is built in the newer APK,
  but that APK has not yet been installed on device.
- Lua VAO support separately requires the ARB names for instanced arrays,
  draw-elements-base-vertex, and multi-draw-indirect. `LuaFBOs.cpp` exposes 1D
  texture attachments (`GL_TEXTURE_1D` and `glFramebufferTexture1DEXT`), which
  GLES does not provide. GLES core equivalents or emulation may exist for
  individual operations, but current capability checks and exposed API do not
  select them.

The practical native route is therefore a real GLES renderer adaptation with
desktop compatibility behavior preserved through an explicit compatibility
layer or converted call sites, plus GL4 capability/draw fallbacks and Lua API
handling. This is a substantial renderer milestone; SDL's working EGL surface
alone does not close it. Do not make `haveGL4` true by changing flags alone:
shader translation and draw semantics must be implemented and exercised with
representative BAR rendering workloads first.

## GLES implementation options and acceptance gates

| Route | Compatibility and implementation cost | Measurable gate |
|---|---|---|
| SDL/EGL GLES 3.2 with a compatibility shim | Preserves most existing draw call sites, but the shim must buffer immediate-mode vertices, map fixed-function matrices/state to shaders, decompose quads, and implement save/restore semantics. High cost; Lua's exposed GL API is part of the compatibility surface. | Build a diagnostic renderer with the shim; pass representative HUD, minimap, path, and Lua widget draws; compare captured output against desktop reference screenshots. |
| Convert renderer call sites to a GLES backend | Cleaner GLES usage and less hidden emulation, but changes span HUD, world, effects, models, UI, and Lua bindings. High cost and higher regression risk across BAR content. | Bring up a map scene in stages; require shader/link success, FBO completeness, expected draw counts, no GL errors, and screenshot comparison on the Poco. |
| Keep current GL4 model path | Current capability gates require ARB extension names and GLSL 4.30. The device exposes GLES 3.2 and reports no multi-draw-indirect extension. Needs capability abstraction, an indirect-draw fallback, shader adaptation, and preservation of Lua VAO behavior. High cost. | Run model batching with both many commands and one-command fallback; compare visible model counts and frame time against a desktop capture. |
| Zink over the stock Vulkan driver | Previously measured driver lacks Vulkan `fillModeNonSolid`, `alphaToOne`, and `shaderClipDistance`, below Mesa Zink's documented GL 2.1 baseline. Not currently a usable route without a new driver or Mesa emulation work. Very high cost. | Zink must pass its own profile checks on this exact driver, then report the required desktop GL compatibility profile and pass the Recoil renderer smoke scene. |

The source locations make this a renderer and API compatibility project, not a
context flag change: `GuiHandler.cpp` contains 27 immediate-mode call sites;
`LuaOpenGL.cpp` has 56 matrix-mode calls and exposes immediate mode and 1D
textures; `HUDDrawer.cpp` has compatibility draws; `3DModelVAO.cpp` uses
client arrays and multi-draw-indirect; and `LuaVAOImpl.cpp` requires the same
indirect-draw extension. Begin any implementation with the shared compatibility
contract and capability abstraction, then validate one bounded draw path
before expanding to game scenes. Synchronized simulation code remains outside
this renderer work.
