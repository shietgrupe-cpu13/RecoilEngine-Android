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

The updated APK has not yet been run on the Poco: the device disconnected
before installation (`adb devices` returned no devices). Therefore there are
no measured GLES shader or multi-draw-indirect results yet. Reconnect the
device, install this exact artifact, and record its `SDL_PROBE` diagnostics
before making a renderer feature decision.
