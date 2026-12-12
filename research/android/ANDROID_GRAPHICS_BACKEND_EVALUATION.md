# Android Graphics Backend Evaluation

**Scope:** how Beyond All Reason's Recoil OpenGL renderer can run on Android
ARM64 with a Mali-G720 GPU, preserving the OpenGL surface that BAR's Lua
content expects.

---

## 1. What BAR actually requires from OpenGL

**[verified]** Context requirements (`rts/Rendering/GlobalRendering.cpp`):
- Default context request is **compatibility profile**
  (`SDL_GL_CONTEXT_PROFILE_COMPATIBILITY`, line 588), with an optional core
  profile (`forceCoreContext`).
- The engine probes `{2.0 … 4.6}` and both core/compat profiles
  (`CreateGLContext`, lines 494-548).
- Minimum accepted: **GL 3.2** + working FBOs
  (`if (!GLAD_GL_VERSION_3_2 || !FBO::IsSupported())`, line 960).
- Shaders are written `#version 150 compatibility`
  (lines 969-983), using compatibility-profile features.
- The engine enumerates extensions with `glGetStringi` (GL 3.0+), checks
  `GL_ARB_*` functionality (indicative/draw-indirect, buffer storage,
  multi-draw-indirect, copy-buffer, seamless cubemap, clip control,
  texture query LOD, explicit attrib locations, debug output), and exposes GL
  to Lua.

**[docs]** `docs/PORTING_PRINCIPLES.md` rule 4: Recoil exposes OpenGL up to 4.6
*compatibility* profile to game Lua; BAR's rendering widgets call it. The GL
surface therefore cannot be trimmed to what the engine core uses.

**[verified]** Rendering uses modern-but-not-exotic GL: VAOs, FBOs, PBOs,
`glMapBufferRange`, `glTexStorage`, `glMultiDrawElementsIndirect`,
`glBufferStorage` (when available), `glDebugMessageCallback`, and optional
geometry shaders. No compute-shader renderer was found in the render path
search; the engine is a classic forward/deferred GL renderer.

**Conclusion:** the requirement is essentially "desktop OpenGL 4.x
compatibility profile, or a faithful translation of it". Android's native API
is OpenGL ES 3.2, which is *not* that.

---

## 2. Current context and present flow

**[verified]** `CGlobalRendering::CreateWindowAndContext`
(`GlobalRendering.cpp:550-639`):
1. `SDL_Init(SDL_INIT_VIDEO)`.
2. Set GL attributes (RGBA8, depth 24, stencil 8, double buffer, profile,
   context debug flag).
3. `SDL_CreateWindow(..., SDL_WINDOW_OPENGL | ...)`.
4. `CreateGLContext()` → `SDL_GL_CreateContext()`.
5. `gladLoadGL()` and `GLX::Load()` (non-Apple).
6. Present via `SDL_GL_SwapWindow(sdlWindow)` (`GlobalRendering.cpp:785`).

On Android, SDL2 can create an **EGL surface backed by `ANativeWindow`**, but it
requests **GLES** by default. Whether SDL2's Android backend can be made to
request a desktop-GL EGL context depends entirely on the EGL implementation in
the process. Stock Android EGL (`libEGL.so` from the platform) only offers
OpenGL ES. Therefore a desktop-GL path requires the app to bring its own EGL/GL
implementation.

---

## 3. Option A — Mesa Zink on Android (recommended primary)

Path: `Recoil OpenGL → Mesa Zink (GL on Vulkan) → Android Vulkan loader →
Mali-G720 Vulkan driver`.

### Why this is the right family
- It preserves the OpenGL API surface (the porting principle: translate, never
  shrink).
- Zink is exactly what the existing Apple Silicon port uses
  (`docs/PORTING_PRINCIPLES.md`; `Platform/Mac/MacPresentBackend.mm` uses
  `eglBindAPI(EGL_OPENGL_API)` + `eglCreateContext` with
  `EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT`).
- Zink is a mature Mesa Gallium driver; it has been used to run desktop-GL
  applications on Android Vulkan drivers in third-party projects (e.g.
  Winlator-style stacks) **[assumption based on general knowledge; not verified
  in this repo]**.

### What Android adds beyond the macOS case
1. **EGL/GL must be bundled.** The app cannot replace the platform `libEGL` for
   other apps, but it can ship its own `libEGL.so`/`libGLESv2.so`-named Mesa
   libraries in its native lib dir and have its own process resolve them first.
   This is the standard "custom Mesa driver in APK" approach. Exact loader
   namespace behavior **[needs verification]** on Android 16.
2. **WSI:** Mesa needs an Android Vulkan WSI path (`VK_KHR_android_surface`)
   with the `ANativeWindow` obtained from SDL. Mesa has Android platform
   support (`mesa/src/vulkan` + `Android.mk`/`meson` Android builds, gralloc
   support). Whether the specific Mesa version has a working Zink+Android WSI
   combination must be validated.
3. **Vulkan loader:** Android provides `libvulkan.so`; the Mali driver is
   present on the device. No loader bundling is normally required.
4. **Vulkan features required by Zink:** Zink needs a fairly complete Vulkan
   1.1/1.2 feature set plus extensions such as `VK_EXT_transform_feedback`
   (for GL transform feedback), `VK_EXT_conditional_rendering`,
   `VK_EXT_vertex_attribute_divisor`, `VK_KHR_maintenance*`,
   `VK_EXT_robustness2` (nullDescriptor) in some configurations. Mali-G720
   supports Vulkan 1.3 per Arm's public specs; the exact extension set exposed
   by the device's driver **[needs device measurement]** (`vulkaninfo` / a
   probe APK).
5. **Compatibility profile:** Zink can expose a compatibility context
   (`GLX_EXT`/EGL compat). On macOS the fork proved GL 4.6 compatibility via
   Zink+KosmicKrisp. Whether Zink on Mali exposes 4.x compatibility (and which
   legacy features: immediate mode, display lists, fixed-function matrix
   stack) is exactly what must be measured. Zink implements GL compatibility
   for a large subset, but Mali driver gaps can surface as missing
   functionality rather than a failed context.
6. **Geometry shaders:** may be unavailable if the Vulkan driver does not
   expose `geometryShader`. The fork's `92085c2165` ("probe the geometry-shader
   stage; refuse GS compiles when it is dead") becomes directly relevant.

### Reusable pieces from the Mac implementation
- The architectural seam: a platform present/EGL backend behind
  `MacPresent::*`-style functions called from `CGlobalRendering`
  (`MacPresentBackend.h`). An `AndroidPresentBackend` can mirror this.
- The EGL bootstrap sequence (`eglGetDisplay`, `eglInitialize`,
  `eglBindAPI(EGL_OPENGL_API)`, `eglChooseConfig`, `eglCreatePbufferSurface`,
  `eglCreateContext` compat-first, `eglMakeCurrent`,
  `eglGetProcAddress` → glad).
- The lesson that the present path is a real performance cost (the Mac port
  went from ~30 ms to ~1 ms by avoiding a synchronous readback;
  `docs/PERF_REVIEW.md`). On Android, using an **EGL window surface** directly
  (instead of a pbuffer + readback) should be the goal where possible;
  `eglSwapBuffers` presents to `ANativeWindow`.
- **Not reusable:** KosmicKrisp, Metal, IOSurface, CAMetalLayer,
  `MetalPresent.mm`, macOS window/backing-scale logic.

### Risks
- Mesa version/patch set for Android is a separate build from the macOS
  KosmicKrisp set; the macOS Mesa patches are Metal-specific and do not apply.
- Driver bugs on Mali Vulkan are the main unknown.
- Performance of Zink on a mobile GPU is unproven for BAR's draw counts.

---

## 4. Option B — Native Vulkan renderer

**[verified]** There is **no Vulkan renderer in the engine**: a repository-wide
search for `Vulkan|VK_|vkCreate` in `rts/**/*.{cpp,h,hpp}` found only a comment
in `GlobalRendering.cpp:922`. There is no upstream Vulkan backend to adopt.

Building one would mean:
- A renderer abstraction layer that does not currently exist (the engine calls
  GL directly throughout `rts/Rendering`, `rts/Lua/LuaOpenGL.cpp`, etc.).
- Reimplementing all GL semantics BAR's Lua exposes.
- Years of work relative to this project.

**Verdict: not an initial milestone; not a fallback either.** It is only
relevant as a long-term upstream direction.

---

## 5. Option C — OpenGL ES adaptation

Android's native API is GLES 3.2. To use it directly, the engine would need:

1. **Remove compatibility-profile dependence.** BAR's Lua widgets and parts of
   the engine use immediate mode (`glBegin/glEnd`), display lists, the
   fixed-function matrix stack, `glTexEnv`, quads, polygon mode, and
   `#version 150 compatibility` GLSL. Each is absent in GLES.
2. **Shader porting:** rewrite `#version 150 compatibility` shaders to
   `#version 300 es` (or 310/320 es) with explicit attribute/varying/uniform
   declarations. **[verified]** shader headers are built in
   `GlobalRendering.cpp:969-983`.
3. **Lua GL surface:** `rts/Lua/LuaOpenGL.cpp` exposes desktop GL to games; BAR
   content is checksummed and identical across players, so its GL calls cannot
   be changed per-platform without breaking content compatibility. The engine
   would have to emulate the missing GL entry points on GLES.
4. **Framebuffer/format differences**, no `GL_ARB_*` desktop extensions,
   different texture-format support, no `glGetStringi`-style extension parity
   guarantees on old drivers (GLES 3.0 has it).

**Verdict:** technically possible but a major rendering-system rewrite plus a
compatibility shim for Lua GL. It violates the "translate, never shrink" rule
and is strictly worse than Zink for the first port.

---

## 6. Option D — ANGLE (GLES on Vulkan)

ANGLE translates OpenGL ES (not desktop GL) to Vulkan. It does not solve the
compatibility-profile problem: the engine would still need the GLES port from
Option C. **Verdict: not a solution to BAR's requirement.**

---

## 7. Comparison

| Option | Preserves BAR GL surface | Effort | Risk | Initial milestone viable |
|---|---|---|---|---|
| **A. Mesa Zink → Mali Vulkan** | Yes (if compat profile works) | Medium (Mesa build + EGL backend) | Mali driver gaps, perf | Yes, after headless |
| B. Native Vulkan renderer | N/A (new API) | Very high | Very high | No |
| C. GLES port + shim | No (shrink) | Very high | High | No |
| D. ANGLE | No (GLES only) | High | Medium | No |

---

## 8. Recommendation

**Primary:** Mesa Zink on Android running over the device's Vulkan
(`Mali-G720`), with an `AndroidPresentBackend` that owns EGL context creation
(compatibility profile first, core fallback) and presents through
`eglSwapBuffers` on the `ANativeWindow` from SDL.

**Fallback:** if the Mali Vulkan driver cannot provide the features Zink
requires for a compatibility context, fall back to a **Zink core-profile**
context plus targeted engine fixes (the fork already contains core-profile
fixes: `1818272882`, `51332d7186`), accepting a smaller GL surface for Lua and
documenting missing functionality. Only if Zink is fundamentally unusable
should a GLES adaptation be reconsidered.

**Do not** start by rewriting the renderer.

---

## 9. Validation criteria for graphics

1. A minimal Android APK that creates an EGL context via bundled Mesa and
   prints `glGetString(GL_VERSION/GL_RENDERER)` showing `zink Vulkan ... (Mali)`
   and a GL version ≥ 3.2 compatibility.
2. The engine reaches `CheckGLExtensions` without an "update your GPU drivers"
   fatal and logs the renderer string.
3. Menu renders (RmlUi) before any 3D scene.
4. A skirmish scene renders without GL errors for 10+ minutes.
5. Frame time measured on device; no claim without measurement.
6. Cross-check: the same APK on a second Android device (different GPU) to
   separate BAR bugs from Mali-specific bugs.
