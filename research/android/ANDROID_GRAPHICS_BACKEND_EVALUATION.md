# Android Graphics Backend Evaluation

**Baseline:** upstream `beyond-all-reason/RecoilEngine` master `c0406e7479`
**Target:** Poco X7 Pro, Mali-G720, Android 16

> **Evidence labels:** **[verified]** source-checked · **[upstream]** ·
> **[hypothesis]** unproven · **[device]** requires an on-device probe.

---

## 1. What BAR actually requires from OpenGL (source audit)

This audit is the basis for rejecting GLES and for defining what Zink must
provide.

### 1.1 Context and version

**[verified]** `rts/Rendering/GlobalRendering.cpp`:
- Default request is the **compatibility profile**
  (`SDL_GL_CONTEXT_PROFILE_COMPATIBILITY`, line 588), with an optional core
  profile (`forceCoreContext`).
- The engine probes versions `{2.0 … 4.6}` in both core and compat profiles
  (`CreateGLContext`, lines 494-548).
- **Enforced startup minimum: the configured context minimum plus shader
  support.** `GLContextMajorVersion` defaults to **3**, `GLContextMinorVersion`
  to **0** (`GlobalRendering.cpp:61-62`), and `CheckGLContextVersion`
  (lines 2397-2417) aborts if the created context is lower. GLSL support is
  required at GL 2.0 (`GlobalRendering.cpp:1079-1084`).
- **GL 3.2 is not a global hard floor. [corrected]** The `GLAD_GL_VERSION_3_2`
  check at line 960 belongs to `ProbeGeometryShaderStage()` (the geometry stage
  probe), not to startup.
- **Practical floor is 3.2 anyway:** shader headers use
  `#version 150 compatibility` (GLSL 1.50 = GL 3.2) at `GlobalRendering.cpp:969-983`,
  and `#version 130` (GL 3.0) elsewhere. A 3.0 context would fail those shader
  compiles, so a 3.2+ compatibility context is the realistic target.

### 1.2 Mandatory extensions in a compatibility context

**[verified]** `CheckGLExtensions` (`GlobalRendering.cpp:893-915`) throws
`unsupported_error` unless all of these are present:

```
GL_ARB_multitexture
GL_ARB_texture_env_combine
GL_ARB_texture_compression
GL_ARB_texture_float
GL_ARB_texture_non_power_of_two
GL_ARB_framebuffer_object
```

These are GL 1.3/2.0/3.0-era features, but the engine checks the ARB names in
compat mode, so Zink must advertise them (Mesa's Zink normally does for these
core-in-GL3 features). In a **core** context the check is skipped
(`GlobalRendering.cpp:887-891`, fork-only commit `1818272882`, not upstream).

### 1.3 Compatibility-profile reliance (why GLES is not a small port)

**[verified]** Occurrences in `rts/Rendering`, `rts/Lua`, `rts/Game`,
`rts/Sim`, `rts/Menu`, `rts/Rml`:

| Legacy GL usage | Occurrences |
|---|---|
| `glMatrixMode` | 172 |
| `glColor4*` | 109 |
| `glPushMatrix` | 96 |
| `glVertex2*` | 74 |
| `glLoadIdentity` | 64 |
| `glVertex3*` | 58 |
| `glBegin` / `glEnd` | 46 / 46 |
| `glPolygonMode` | 33 |
| `glRect*` | 18 |
| `glColor3*` | 18 |
| `glCallList` | 14 |
| `glTexEnv*` | 11 |
| `glNewList` | 5 |

These are fixed-function pipeline, immediate mode, display lists and the matrix
stack. They are absent from OpenGL ES. BAR's Lua content also calls GL directly
and is checksummed identically across players, so the engine cannot simply
change it per platform.

### 1.4 Shader language versions

**[verified]** Inline shader strings: `#version 130` (11), `#version 150
compatibility` (4), `#version 150` (2), `#version 430 core` (2). The two
`430 core` shaders are a **runtime capability probe**
(`CGlobalRendering::CheckShaderGL4`, `GlobalRendering.cpp:2273-2320`), not
mandatory rendering.

### 1.5 GL4 is optional

**[verified]** `GlobalRendering.cpp:1156-1160`:
```
haveGL4  = GLAD_GL_ARB_multi_draw_indirect;
haveGL4 &= GLAD_GL_ARB_uniform_buffer_object;
haveGL4 &= GLAD_GL_ARB_shader_storage_buffer_object;
haveGL4 &= CheckShaderGL4();
haveGL4 &= !forceDisableGL4;
```
`haveGL4` gates optional fast paths; the engine has fallbacks. So the
**mandatory** target is a compatibility context at least at the configured
minimum (default 3.0, practically 3.2 because of GLSL 1.50 shaders) + the six
ARB extensions + the legacy pipeline, not GL 4.6.

---

## 2. Current context and present flow

**[verified]** `CGlobalRendering::CreateWindowAndContext`
(`GlobalRendering.cpp:550-639`):
1. `SDL_Init(SDL_INIT_VIDEO)`.
2. Set GL attributes (RGBA8, depth 24, stencil 8, double buffer, profile, debug).
3. `SDL_CreateWindow(..., SDL_WINDOW_OPENGL | ...)`.
4. `CreateGLContext()` → `SDL_GL_CreateContext()`.
5. `gladLoadGL()`; `GLX::Load()` on non-Apple.
6. Present via `SDL_GL_SwapWindow(sdlWindow)` (`GlobalRendering.cpp:785`).

Stock Android EGL only offers OpenGL ES, so SDL's Android backend cannot give a
desktop-GL context by itself. A desktop-GL path requires the app to bring its
own EGL/GL implementation.

---

## 3. Option A — Mesa Zink on Android (primary experimental route)

Path: `Recoil OpenGL -> Mesa Zink (GL on Vulkan) → Android Vulkan loader →
Mali-G720 Vulkan driver`.

### 3.1 Why the family fits
- It preserves the OpenGL API surface (translate, never shrink).
- Zink is what the Apple Silicon port uses; Mesa's Zink is a mature Gallium
  driver with a large GL compatibility surface.
- Mesa has Android platform support and Zink runs on Vulkan drivers in
  third-party Android projects **[hypothesis from general knowledge; not proven
  in this repo]**.

### 3.2 Mali Vulkan 1.3 does **not** prove Zink compatibility
Arm's Mali-G720 supports Vulkan 1.3 **[vendor]**, but Zink needs specific
Vulkan features/extensions and correct behavior, not just a version number.
Critical unknowns:
- `VkPhysicalDeviceFeatures::geometryShader` (if false, GEOMETRY shaders must be
  refused; the fork already has `92085c2165` for this).
- Transform feedback (`VK_EXT_transform_feedback`) for GL transform feedback.
- `VK_EXT_conditional_rendering`, `VK_EXT_vertex_attribute_divisor`,
  `VK_KHR_maintenance*`, `VK_EXT_robustness2` (`nullDescriptor`) depending on
  Zink version/configuration.
- Descriptor limits, memory types, and Mali driver quirks under Zink's usage
  patterns.
- Whether Zink can create a **compatibility-profile** context on Mali and which
  legacy features (immediate mode, display lists, matrix stack) it actually
  implements.

The extension set must be read from the device (`vulkaninfo`-style probe or a
small APK) before any graphics milestone is scheduled. **[device]**

### 3.3 What Android adds beyond macOS
1. **EGL/GL must be bundled.** Ship Mesa's `libEGL.so`/`libGLESv2.so`-named
   libraries in the APK native lib dir and ensure the process resolves them.
   Android linker-namespace behavior for same-named system libraries must be
   verified. **[device]**
2. **WSI:** Mesa needs the Android Vulkan WSI (`VK_KHR_android_surface`) and an
   `ANativeWindow` from SDL (`SDL_SysWMinfo.android.window`). Mesa's Android
   gralloc support must be part of the build.
3. **Vulkan loader:** Android provides `libvulkan.so` and the Mali driver; no
   loader bundling is normally needed.
4. **Surface model:** prefer an **EGL window surface** (`eglSwapBuffers` on the
   `ANativeWindow`) over a pbuffer + readback. This is the opposite of the
   macOS pbuffer→CAMetalLayer design and avoids a costly readback.

### 3.4 Reusable from the Mac implementation
- The **architectural seam**: a platform present/EGL backend behind a small
  interface (`MacPresentBackend.h` mirrors what `AndroidPresentBackend` would be),
  called from `CGlobalRendering`.
- The EGL bootstrap sequence (`eglGetDisplay`, `eglInitialize`,
  `eglBindAPI(EGL_OPENGL_API)`, `eglChooseConfig`, `eglCreateContext`
  compat-first, `eglMakeCurrent`, `eglGetProcAddress` → glad).
- The lesson that the present path dominates frame cost (`docs/PERF_REVIEW.md`).

### 3.5 Explicitly **not** reusable
KosmicKrisp, Metal, `MetalPresent.mm`, CAMetalLayer, IOSurface, the macOS
pbuffer present pipeline, macOS backing-scale logic. **Do not copy the Metal
presentation pipeline.**

### 3.6 Risks
- Mali Vulkan driver bugs under Zink.
- Mesa-for-Android is a separate build from the macOS KosmicKrisp set; the
  macOS Mesa patches are Metal-specific and do not apply.
- Unproven performance for BAR's draw counts.

---

## 4. Option B — Native Vulkan renderer

**[verified]** There is **no Vulkan renderer in the engine**: a search for
`Vulkan|VK_|vkCreate` across `rts/**/*.{cpp,h,hpp}` found only a comment at
`GlobalRendering.cpp:922`.

Adopting one requires a renderer abstraction that does not exist, reimplementing
all GL semantics BAR's Lua uses, and years of work. **Verdict: not an initial
milestone and not a fallback.**

---

## 5. Option C — OpenGL ES adaptation

GLES 3.2 lacks compatibility-profile features that BAR uses pervasively (§1.3).
A GLES port would require:
1. Removing compatibility-profile dependence (immediate mode, display lists,
   matrix stack, `glTexEnv`, quads, polygon mode).
2. Rewriting every `#version 130/150 compatibility` shader to GLSL ES.
3. A compatibility shim for the Lua-exposed GL surface (`LuaOpenGL.cpp`) so BAR
   content runs unchanged.
4. Reworking texture formats, framebuffers and extension checks.

**Verdict: a renderer rewrite plus a GL emulation layer. Not recommended for a
first port.**

---

## 6. Option D — ANGLE (GLES on Vulkan)

ANGLE translates OpenGL ES, not desktop GL. It does not solve §1.3 and would
still require the GLES port. **Verdict: not a solution.**

---

## 7. Comparison

| Option | Preserves BAR GL surface | Effort | Risk | Initial milestone viable |
|---|---|---|---|---|
| **A. Mesa Zink → Mali Vulkan** | Yes if compat profile works | Medium (Mesa build + EGL backend + PoC) | Mali driver gaps, perf | Yes, after headless |
| B. Native Vulkan renderer | N/A (new API) | Very high | Very high | No |
| C. GLES port + shim | No (shrink) | Very high | High | No |
| D. ANGLE | No (GLES only) | High | Medium | No |

---

## 8. Recommendation

**Primary experimental route:** Mesa Zink on Android over the device's Vulkan,
with an `AndroidPresentBackend` that owns EGL context creation (compatibility
profile first, core fallback) and presents via `eglSwapBuffers` on the
`ANativeWindow` from SDL.

**Mandatory proof of concept before committing to the port:** a minimal native
Android APK that:
1. obtains the `ANativeWindow` from SDL,
2. initializes bundled Mesa EGL,
3. creates an OpenGL compatibility context,
4. prints `glGetString(GL_VERSION/GL_RENDERER/GL_VENDOR)` and the extension list,
5. clears the screen (visible color) and swaps.

Only when that shows `zink Vulkan ... (Mali-G720)` with GL ≥ 3.2 compatibility
and the six required ARB extensions should the graphics milestone proceed.

**Fallback:** if compatibility is refused, try a Zink core-profile context plus
the core-profile engine fixes (`1818272882`), accepting a reduced Lua GL surface
and documenting what is missing.

**Do not** start by rewriting the renderer.

---

## 9. Validation criteria

1. Probe APK shows a Zink GL context with the required version/extensions
   (recorded, not assumed).
2. Engine reaches `CheckGLExtensions` without an "update your GPU drivers"
   fatal and logs the renderer string.
3. Menu (RmlUi) renders.
4. A skirmish scene renders without GL errors for 10+ minutes.
5. Frame time measured on device; no claim without measurement.
6. Cross-check on a second Android GPU to separate BAR bugs from Mali bugs.
