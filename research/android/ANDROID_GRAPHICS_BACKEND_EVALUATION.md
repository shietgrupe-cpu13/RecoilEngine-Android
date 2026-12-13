# Android Graphics Backend Evaluation

**Baseline:** upstream `beyond-all-reason/RecoilEngine` master `c0406e7479`
**Target:** Poco X7 Pro (`2412DPC0AG`), Mali-G720 MC7, Android 16-class OS (device reports API 37)

> **Evidence labels:** **[verified]** source-checked in this worktree ·
> **[device]** measured on the connected Poco X7 Pro (re-verified by this audit via
> `adb`) · **[vendor]** Arm/MediaTek specification · **[docs]** official Mesa/Android
> documentation · **[hypothesis]** unproven · **[estimate]** engineering judgement.

---

## 0. Decision summary

| Route | Status after this research |
|---|---|
| **Mesa Zink → Mali Vulkan** | **Blocked on the stock driver.** Device lacks `fillModeNonSolid`, `alphaToOne`, `shaderClipDistance`, which Mesa documents as required even for Zink's GL 2.1 minimum. |
| **Native Vulkan renderer** | No Vulkan renderer exists in the engine; not an initial milestone. |
| **GLES 3.2 compatibility layer** | **Viable direction**, with a bounded but substantial scope documented in §6. |
| **gl4es** | GL 2.x/GLES2 shim; insufficient as the base (no MRT FBO, crude shader conversion). Useful as an FPE design reference. |
| **PanVK / Panfrost** | Supports the G720 on Linux, but needs the panfrost DRM kernel driver; not usable inside a stock Android app. |
| **Software rasterizer (llvmpipe)** | Correctness oracle only; not playable. |

**Recommendation:** pursue a GLES 3.2 renderer adaptation (compatibility layer for the legacy surface, native GLES for the modern paths), while keeping a patched-Zink experiment as an unproven parallel research track. Every graphics claim must be validated on the device.

---

## 1. What BAR actually requires from OpenGL (source audit)

### 1.1 Context and version

**[verified]** `rts/Rendering/GlobalRendering.cpp`:
- Default request: **compatibility profile** (`SDL_GL_CONTEXT_PROFILE_COMPATIBILITY`, line 588); core is optional (`forceCoreContext`).
- Probes `{2.0 … 4.6}` in both profiles (`CreateGLContext`, lines 494-548).
- Enforced minimum: the configured context version (`GLContextMajorVersion=3`, `GLContextMinorVersion=0`, lines 61-62) via `CheckGLContextVersion` (lines 2397-2417), plus GLSL 2.0 (`GlobalRendering.cpp:1079-1084`).
- **GL 3.2 is not a startup floor**: line 960 is the geometry-stage probe guard. Practically, shaders use up to GLSL 1.50 (`#version 150 compatibility`, lines 969-983), so 3.2 compatibility is the realistic floor.

### 1.2 Mandatory extensions in a compatibility context

**[verified]** `CheckGLExtensions` (`GlobalRendering.cpp:893-915`) throws unless present:
`GL_ARB_multitexture`, `GL_ARB_texture_env_combine`,
`GL_ARB_texture_compression`, `GL_ARB_texture_float`,
`GL_ARB_texture_non_power_of_two`, `GL_ARB_framebuffer_object`.
In a core context the check is skipped (fork-only `1818272882`, not upstream).

### 1.3 Compatibility-profile reliance (whole engine, `rts/` excluding `lib/`)

**[verified]** occurrence counts:

| Legacy GL usage | Count | | Legacy GL usage | Count |
|---|---|---|---|---|
| `glMatrixMode` | 178 | | `glPolygonMode` | 36 |
| `glPopMatrix` | 113 | | `glScalef` | 32 |
| `glPushMatrix` | 112 | | `glClipPlane` | 27 |
| `glLoadIdentity` | 89 | | `glTranslatef` | 27 |
| `glLineWidth` | 62 | | `glMultMatrixf` | 25 |
| `glEnd` / `glBegin` | 46 / 46 | | `glLoadMatrixf` | 25 |
| `GL_QUADS` | 43 | | `glRotatef` | 25 |
| `glPopAttrib` / `glPushAttrib` | 42 / 41 | | `glVertexPointer` | 21 |
| `glDisable/EnableClientState` | 39 / 39 | | `glTexCoordPointer` | 15 |
| | | | `glCallList` | 14 |
| | | | `glAlphaFunc` | 12 |
| | | | `glTexEnv` | 11 |
| | | | `glReadBuffer` / `glDrawBuffer` | 8 / 7 |
| | | | `GL_QUAD_STRIP` | 7 |
| | | | `glShadeModel` | 7 |
| | | | `glNewList` / `glGenLists` | 5 / 4 |
| | | | `glLogicOp` | 4 |
| | | | `GL_POLYGON` | 3 |
| | | | `glPointSize` | 3 |

No fixed-function lighting/material/fog calls were found (0 hits for `glLight`, `glMaterial`, `glFog`, `glColorMaterial`), which limits the emulation scope.

### 1.4 Where the legacy surface lives

**[verified]** per-area counts of the most problematic tokens:

| Area | Hits | Files |
|---|---|---|
| `rts/Rendering` | 342 | 41 |
| `rts/Game` | 117 | 9 |
| `rts/Lua` | 90 | 5 |
| `rts/Map` | 12 | 2 |
| `rts/aGui` | 11 | 6 |

Largest single files: `Lua/LuaOpenGL.cpp` (78), `Game/UI/GuiHandler.cpp` (53), `Rendering/GL/VertexArray.cpp` (36), `Game/UI/MiniMap.cpp` (34), `Env/GrassDrawer.cpp` (33), `Units/UnitDrawer.cpp` (32), `Env/DynWater.cpp` (23), `HUDDrawer.cpp` (23), `Env/BumpWater.cpp` (19).

Immediate mode is highly concentrated **[verified]**: `GuiHandler.cpp` 27, `LuaOpenGL.cpp` 8, `HUDDrawer.cpp` 5, `DynWater.cpp` 3, `HAPFSPathDrawer.cpp` 2, and one each in `TracerProjectile.cpp`, `GeometryBuffer.cpp`, `Combiner.cpp`.

### 1.5 Existing modern infrastructure (why the scope is bounded)

- **[verified]** `rts/Rendering/GL/VertexArray.cpp`: `CVertexArray` is the central dynamic-geometry path, using client-side arrays (`glEnableClientState` + `glVertexPointer` + `glDrawArrays`, lines ~213-280). **77 call sites in 13 files.**
- **[verified]** The renderer already uses VAOs/VBOs in the model path (`3DModelVAO.cpp`, `VBO.cpp`, `StreamBuffer.cpp`, `VAO.cpp`).
- **[verified]** `GL::State` + `GL::SubState` (`Rendering/GL/State.h`, `SubState.h`) already track and restore GL state (`StateAttribute<&glPolygonMode, GL_POLYGON_MODE>` is specialized), and `GLMatrixStateTracker` tracks matrix modes/depths. This is a ready-made foundation for a GLES compatibility layer.
- **[verified]** Only **23 inline shader programs** exist (all shaders are inline strings; no `.glsl` files). `#version` distribution: `130` (11), `150 compatibility` (4), `150` (2), `430 core` (2 probe). Compatibility built-ins used: `gl_Color` 226, `gl_Vertex` 128, `texture2D` 22, `gl_Normal` 10, `gl_ModelViewProjectionMatrix` 2, `gl_FragColor` 2.
- **[verified]** Lua GL exposes **150** functions (`REGISTER_LUA_CFUNC`), of which **58** are marked deprecated (`CondWarnDeprecatedGL`).

---

## 2. Device-verified graphics facts

**[device]** Independently re-measured by this audit on the connected Poco X7 Pro (`2412DPC0AG`, API 37):

```
ro.opengles.version = 196610 (0x00030002 → OpenGL ES 3.2)
vkjson driverName   = Mali-G720 MC7
apiVersion          = 4210688 (Vulkan 1.4 encoding)
fillModeNonSolid    = 0
alphaToOne          = 0
shaderClipDistance  = 0
logicOp             = 1
independentBlend    = 1
geometryShader      = 1
tessellationShader  = 1
dualSrcBlend        = 1
samplerAnisotropy   = 1
depthBiasClamp      = 1
```

This confirms Codex's finding and refines it: the driver has a high Vulkan version and geometry/tessellation support, but lacks three features below Zink's baseline.

---

## 3. Zink assessment (research track, currently blocked)

### 3.1 Mesa's documented minimum [docs]

From `docs.mesa3d.org/drivers/zink.html`, even **OpenGL 2.1** (Zink's minimum) requires:
- `VkPhysicalDeviceFeatures`: `logicOp`, `fillModeNonSolid`, `alphaToOne`, `shaderClipDistance`, `independentBlend`
- Extensions including `VK_KHR_maintenance1/5`, `create_renderpass2`, `imageless_framebuffer`, `timeline_semaphore`, `dynamic_rendering`, `robustness2` (nullDescriptor), `custom_border_color`, `provoking_vertex`, `line_rasterization` (with six line features), `swapchain_mutable_format`, `border_color_swizzle`, `descriptor_update_template`.

The docs note these are "required for correct behavior, but not all of these are validated; instead you'll see rendering-issues and likely validation error, or even crashes." So Zink is not a hard refusal, but a correctness hazard.

### 3.2 Why this matters for BAR specifically [verified]

- `fillModeNonSolid` backs `glPolygonMode`, used **36** times (wireframe modes, path/debug drawing).
- `shaderClipDistance` backs user clip planes; `glClipPlane` is used **27** times.
- `alphaToOne` is less critical but still a documented baseline requirement.

### 3.3 Verdict

Zink on the **stock Mali driver is not a viable basis** for the Recoil renderer: three documented baseline features are missing, and two of them map to GL functionality BAR uses. A Zink build could start and misrender or crash.

**Unproven alternative [hypothesis]:** patch Zink to emulate the three missing features (index expansion for polygon modes, shader-side alpha-to-one, shader-based clip-plane emulation). This means maintaining a Mesa fork and is medium-to-high risk; it should only be pursued in parallel, never as the plan of record.

Android packaging adds further friction [docs]: Mesa is built out-of-tree with Meson + the NDK, and the documented deployment paths are system-image / vendor-partition replacements, not APK-bundled drivers. App-level bundling of EGL/GL is possible in principle but unproven here.

---

## 4. Alternatives researched

### 4.1 PanVK / Panfrost (Mesa's open-source Mali drivers)

**[docs]** Mesa's Panfrost documentation lists **G720 (5th Gen, v12)** with OpenGL 3.1 and Vulkan 1.4 support. This is genuinely interesting: an open desktop-GL implementation exists for this GPU family.

**But it is not usable on stock Android [verified reasoning]:** Panfrost/PanVK are Linux DRM drivers that require the `panfrost` kernel driver and GPU device-node access. A stock Android phone runs MediaTek's Mali kernel driver, and an app has no direct GPU device access. Without root and a custom kernel, this path cannot run inside the BAR app.

### 4.2 gl4es

**[docs]** gl4es provides OpenGL 2.x over GLES 2.0 (and GL 1.5 over GLES 1.1). Its own README lists: crude shader conversion ("only simple shaders"), **no multiple color attachments on framebuffers**, no depth/stencil reads, 0-bit-precision occlusion queries, incomplete `GL_SELECT`.

For Recoil this is insufficient as a base: the engine uses MRT-capable FBO paths, GLSL 1.30/1.50 shaders, VAOs and indirect draws. It is useful only as a reference implementation of fixed-function emulation.

### 4.3 ANGLE

ANGLE translates **GLES**, not desktop GL. It cannot provide the compatibility-profile surface and would still require the GLES adaptation.

### 4.4 Software rasterizer (llvmpipe / lavapipe)

Mesa's llvmpipe provides desktop GL 4.5 on the CPU. It is far too slow for play **[estimate]**, but it is a valuable **correctness oracle**: it can render the same scene on the device for pixel/determinism comparisons while the GLES backend is developed. Similarly, `Zink + lavapipe` could exercise the Zink code path without Mali.

---

## 5. GLES 3.2 capability map

**[verified]** GLES 3.2 provides: VAOs, FBOs (MRT), depth textures, float textures (with `EXT_color_buffer_float`), UBOs, SSBOs, compute, geometry and tessellation shaders, instancing, `glGetStringi`, texture storage, `glMapBufferRange`. It does **not** provide the compatibility-profile features BAR uses.

### 5.1 Desktop feature → GLES 3.2 → emulation strategy

| Desktop GL feature (engine use) | GLES 3.2 | Emulation strategy |
|---|---|---|
| Matrix stack (`glMatrixMode`, `glPushMatrix`, `glMultMatrixf`, `glTranslatef`, `glRotatef`, `glScalef`, ~500 hits) | Absent | CPU matrix stack; feed uniforms to generated shaders. `GLMatrixStateTracker` already models the stack. |
| Attribute stack (`glPushAttrib`/`glPopAttrib`, 83) | Absent | Extend `GL::State`/`SubState` shadow state (already exists). |
| Immediate mode (`glBegin`/`glEnd`, 46) | Absent | Vertex collector → VBO + draw. Concentrated in ~8 files. |
| Client arrays (`glVertexPointer`, `glEnableClientState`, 60+) | Absent (VBO required) | Reimplement `CVertexArray` on VBOs (77 call sites, 13 files). |
| Display lists (`glNewList`, `glCallList`, 23) | Absent | Record and replay; or precompile into VBOs. |
| `glPolygonMode` (36) | Absent | Separate line/point index draws. |
| `glClipPlane` (27) | Absent | Shader-based clipping (`gl_ClipDistance` with `EXT_clip_cull_distance`, or discard by plane distance). |
| `glAlphaFunc` (12) | Absent | Fragment shader `discard`. |
| `glLogicOp` (4) | Absent | Blend-mode or shader emulation. |
| `glLineWidth` (62) | Only 1.0 for lines | Screen-space line expansion or shader. |
| `glTexEnv` (11) | Absent | Bake into shader. |
| `glShadeModel` (7) | Flat only | Shader qualifier. |
| `glDrawBuffer`/`glReadBuffer` (15) | Limited | Rework attachment selection. |
| `glClearDepth` (5) | `glClearDepthf` | Mechanical. |
| Quads/polygons (`GL_QUADS`, `GL_QUAD_STRIP`, `GL_POLYGON`, 53) | Absent | Convert to triangle lists at draw time. |
| GLSL `#version 130/150 compatibility`, `gl_Vertex`, `gl_Color`, `gl_FragColor`, `texture2D` (23 programs) | ES 3.20 differs | Explicit attributes/uniforms/in-out; precision qualifiers. |

---

## 6. Recommended GLES architecture and scope

### 6.1 Architecture

```
BAR Lua GL ─┐
Engine GL ──┼─→ Recoil GL compatibility layer ─→ GLES 3.2 (native Mali driver)
            │     • matrix + attribute shadow state (extend GL::State)
            │     • immediate-mode & client-array → VBO
            │     • display-list recorder
            │     • shader translator (compat built-ins → attributes/uniforms)
            └─→ modern GLES path (VAO/VBO/FBO/shaders)
```

### 6.2 Scope by area [estimate, no fabricated timing]

- **Central abstractions (highest leverage):** `CVertexArray` on VBOs; matrix/attrib state; immediate-mode collector. These cover most of the 342 Rendering hits.
- **Feature emulation:** clip planes, alpha test, polygon modes, line width, tex-env, quads, display lists.
- **Shader porting:** 23 programs, mostly font/water/shadow/radar/LOS/height/metal-extraction/RmlUi.
- **Lua GL surface:** 150 functions, 58 deprecated; map each to GLES core/extension or compat emulation.
- **Capability gating:** GLES-aware `CheckGLExtensions`, `haveGL4=false` paths, extension checks.
- **Per-subsystem visual validation:** terrain, water, units, shadows, particles, UI, minimap.

This is a substantial renderer-compatibility project, not a small port, but the legacy surface is shallow and centralized enough to be tractable.

### 6.3 Why not a full renderer rewrite

A rewrite to a native Vulkan/GLES renderer would also have to reproduce the Lua-visible GL surface (150 functions) because BAR content is checksummed and cannot change per platform. The compatibility layer is therefore the smaller of the two.

---

## 7. Validation gates (each must be evidenced on device)

1. **Probe APK**: GLES 3.2 context on the Poco (already done by Codex) plus an explicit EGL surface destroy/recreate test.
2. **Shader portability gate**: compile all 23 engine shader programs under GLES 3.20 on the device (a small standalone harness before the renderer).
3. **Compatibility-layer unit gate**: matrix stack, attrib shadow state, immediate-mode→VBO, `CVertexArray` VBO path render identical geometry to the desktop/llvmpipe reference for a fixed test scene.
4. **Minimal engine frame**: Android graphical engine variant that creates a window/context and draws one representative scene (clear + font + one terrain quad + one unit model) on the Poco.
5. **Menu render**: RmlUi menu.
6. **Skirmish render**: 10+ minutes, GL error log clean.
7. **Determinism**: the renderer must not change synced simulation output; run the sync test and a demo replay comparison.
8. **Performance**: measured frame time on device (no claim without measurement).

---

## 8. Fact classification

**Verified facts**
- Device is GLES 3.2; Vulkan is high-version with geometry/tessellation, but lacks `fillModeNonSolid`, `alphaToOne`, `shaderClipDistance`.
- Mesa documents those as GL 2.1-baseline Zink requirements.
- BAR uses `glPolygonMode` and `glClipPlane`, which map to two of the missing features.
- The engine's legacy GL surface is broad but concentrated in `CVertexArray`, `GL::State`, matrix tracking, `GuiHandler`, `LuaOpenGL`, and a few drawers.
- Only 23 inline shader programs exist.

**Unproven hypotheses**
- A GLES compatibility layer can cover BAR's renderer with acceptable visual fidelity and performance.
- Patched Zink could emulate the missing features and be correct.
- gl4es-style FPE design can be reused in a hybrid.

**Device-dependent uncertainties**
- Real performance of any GLES path on Mali-G720.
- Whether every BAR rendering feature has a faithful GLES mapping (clip planes, line width, logic op).
- Thermal/memory limits during long matches.
