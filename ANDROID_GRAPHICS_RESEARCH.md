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

The initial SDL probe implementation now exists under `android/sdl-probe/` and
uses SDL 2.30.11 from immutable commit
`fa24d868ac2f8fd558e4e914c9863411245db8fd`. It requests GLES 3.2, logs actual
context details and extensions, paints a basic frame, records SDL lifecycle
events, and stops drawing while backgrounded. The workflow and app source have
not compiled or run yet.

The probe must be built and packaged through GitHub Actions. Its
validation criteria are: APK installs on the Poco; SDL owns and recreates the
surface across pause/resume; a GLES context is made current; actual `GL_VENDOR`,
`GL_RENDERER`, `GL_VERSION`, and extension strings are captured; and the
process survives activity pause/resume and surface destruction/recreation.
The next renderer gate is a small representative engine GL workload, not just
context creation.

## Sources

- Mesa Zink requirements: https://docs.mesa3d.org/drivers/zink.html
- Mesa Android build notes: https://docs.mesa3d.org/android.html
- Device outputs were obtained directly with `adb shell getprop` and
  `adb shell cmd gpu vkjson` / `vkprofiles` on the connected Poco X7 Pro.
