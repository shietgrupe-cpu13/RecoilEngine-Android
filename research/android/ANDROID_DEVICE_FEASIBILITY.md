# Android Device Feasibility — Poco X7 Pro

**Target device:** Poco X7 Pro
**SoC:** MediaTek Dimensity 8400-Ultra
**GPU:** Arm Mali-G720
**OS target:** Android 16 (API 36)
**ABI:** `arm64-v8a`

> **Classification**
> - **[vendor]** manufacturer/Arm published specification.
> - **[source]** derived from engine source in this worktree.
> - **[verified]** independently checked fact.
> - **[hypothesis]** reasoned but unproven.
> - **[device]** requires measurement on the actual device.
>
> No benchmark numbers here are measured. Nothing claims successful device
> execution.

---

## 1. Hardware profile

| Component | Specification | Class |
|---|---|---|
| SoC | MediaTek Dimensity 8400-Ultra, 4 nm | [vendor] |
| CPU | 8 cores: 1× Cortex-A725 @ 3.25 GHz, 3× Cortex-A725 @ 3.0 GHz, 4× Cortex-A520 @ 2.1 GHz | [vendor] |
| GPU | Arm Mali-G720 MC7 | [vendor] |
| GPU APIs | Vulkan 1.3+ and OpenGL ES 3.2; **no desktop OpenGL** | [vendor] |
| Memory | 8 GB or 12 GB LPDDR5X | [vendor] |
| Storage | UFS 4.0 | [vendor] |
| Display | 6.67" AMOLED, 120 Hz, ~1.5K (2712×1220) | [vendor] |
| OS | Android 16 on this target | [vendor] |

Exact clocks, driver version and Vulkan extension list must be read from the
device (`/proc/cpuinfo`, a Vulkan probe). **[device]**

---

## 2. Verified facts vs corrected findings

**Verified facts**
- **[device]** Device `2412DPC0AG`, API 37, reports `ro.opengles.version=196610`
  (OpenGL ES 3.2). An SDL/EGL probe by Codex created a GLES 3.2 context
  (`ARM` / `Mali-G720 MC7`) and survived pause/resume.
- **[device]** `cmd gpu vkjson` reports a high Vulkan version and
  `geometryShader=1`, `tessellationShader=1`, `logicOp=1`, `independentBlend=1`,
  but `fillModeNonSolid=0`, `alphaToOne=0`, `shaderClipDistance=0`.
- **[docs]** Mesa requires those three features even for Zink's OpenGL 2.1
  minimum.
- **[docs]** NDK r28+ compiles 16 KB-aligned by default; Google Play requires
  16 KB support for apps targeting API 35+ from 2027-02-01.
- The GPU has no desktop OpenGL; BAR requires desktop GL compatibility
  (`ANDROID_GRAPHICS_BACKEND_EVALUATION.md` §1). **[verified]**
- BAR's enforced minimum is the configured context version (default 3.0) +
  GLSL 2.0, with a practical 3.2 floor; GL4 is optional. **[source]**

**Corrected findings**
- "Mali supports Vulkan 1.3, so Zink will work" is **not** a valid inference,
  and on this device Zink is now **measured blocked**: three features below its
  documented baseline are absent. A GLES 3.2 compatibility layer is the viable
  direction. **[corrected]**
- Zink remains a *research track* (e.g. a patched Mesa that emulates the missing
  features), not the plan of record. **[corrected]**

---

## 3. CPU scheduling and heterogeneous cores

- Android uses a heterogeneous 1+3+4 topology with EAS scheduling. **[vendor]**
- **[source]** The engine reads `/sys/devices/system/cpu/...` and classifies
  ARM cores by cache size (`rts/System/Platform/Linux/CpuTopology.cpp:335`).
  The prime A725 and the three A725 cores may classify identically.
- **[source]** `Threading::SetAffinity` uses `sched_setaffinity`
  (`rts/System/Platform/Threading.cpp:275-311`). Android intersects the mask
  with the app's cpuset; background apps may be restricted to a small cpuset.
- **Recommendation:** no hard pinning by default on Android; keep the existing
  knobs for experiments. **[hypothesis, to measure]**

---

## 4. GPU and graphics feasibility

- Mali-G720 exposes Vulkan 1.3 and GLES 3.2 **[vendor]**; BAR needs desktop GL,
  so the experimental path is Mesa Zink over Mali Vulkan.
- The decisive unknowns are the Vulkan extension set and Zink's
  compatibility-profile correctness on Mali. Both are **[device]** items,
  obtainable with a probe APK before committing.
- The ~1.5K display argues for rendering at a reduced scale on first bring-up.
  **[hypothesis]**

---

## 5. Memory pressure

- BAR loads the game archive, map, unit models/textures, Lua state and the
  simulation; several GB is plausible for a large match. **[hypothesis]**
- Android's low-memory killer is a real risk on 8 GB devices when backgrounded.
- Mitigations: `largeHeap="true"`, texture/LOD reductions, smaller defaults,
  release caches on `onTrimMemory`/pause. **[hypothesis]**

---

## 6. Thermal throttling

- A phone cannot sustain desktop-class load. The simulation is CPU-bound and the
  Zink/GPU path adds GPU load; sustained clock drops after minutes are expected.
  **[hypothesis]**
- Mitigations: frame cap, lower shadow/terrain/particle settings, simulation
  speed options. Measure with `dumpsys thermalservice` and thermal zones.
  **[device]**

---

## 7. Simulation performance

- BAR lockstep cost scales with unit count, pathfinding and Lua gadget work.
- **[hypothesis]** Skirmish-size games should be viable; large 8-player games
  with thousands of units may need reduced simulation speed or settings. This is
  an estimate, not a measurement.
- Determinism is non-negotiable: no fast-math, no FMA contraction
  (`docs/PORTING_PRINCIPLES.md` rule 3).

---

## 8. Rendering bottlenecks

- Zink adds a translation layer; Mali Vulkan is tuned for GLES-style workloads.
  Draw-call overhead and shader translation are likely costs. **[hypothesis]**
- Heaviest costs: unit models/instancing, shadows, terrain, particles,
  post-processing. The fork's `LuaVAO` primitive-restart fix (`e34e563829`) and
  Zink-oriented GL fixes are relevant.

---

## 9. Mobile-specific optimization candidates

| Area | Candidate | Status |
|---|---|---|
| Resolution | Dynamic render scale | Config exists; a scale knob is needed |
| Shadows | Lower/disable shadow map | Existing config |
| Terrain | Lower LOD/detail | Existing config |
| Particles | Reduce budget | Existing config |
| Post-processing | Disable on mobile | Existing config |
| Texture memory | ETC1/ETC2 (`rg-etc1`, `squish` vendored) | Reuse |
| Draw calls | Instancing/visibility sorting | Existing |
| Threading | Worker count sized to A725 cores | Config; measure |
| Audio | OpenAL Soft AAudio backend | New backend config |

---

## 10. Audio and lifecycle

- OpenAL Soft needs an Android backend (AAudio preferred on Android 16, OpenSL
  ES fallback); SDL audio is an alternative. Audio focus loss, calls and
  background pauses must be handled by the Activity glue.
- The app must survive `onPause` and surface destruction; the GL context and
  window must be recreated, not assumed persistent.

---

## 11. 16 KB page size

- **[docs]** Android 15+ devices may use 16 KB pages; Google Play requires
  16 KB support for apps targeting Android 15 (API 35)+ from **2027-02-01**.
- **[docs]** NDK r28 and higher compile 16 KB-aligned by default. NDK r27 and
  lower need `-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384` plus
  `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES`.
- **[docs]** `PAGE_SIZE` is undefined on 64-bit ABIs by default on NDK r28+;
  code must use `sysconf(_SC_PAGESIZE)`/`getpagesize()`. Custom allocators
  (`smmalloc`, `mimalloc`) should scale release thresholds by the runtime page
  size and align pools to it.
- Verify with `llvm-readelf -lW` (`LOAD`/`GNU_RELRO` alignment ≥ 0x4000) and
  `zipalign -c -P 16 -v 4`. **[device]** for the Poco's actual page size.

---

## 12. Validation strategy

1. **Probe APK** (no engine): Vulkan device/extension dump, EGL context probe,
   `glGetString` through Zink, CPU topology dump, `getconf PAGE_SIZE`.
2. **Headless engine** on device via `adb shell`: VFS init, Lua load, short
   simulated run, clean exit.
3. **Menu render** (RmlUi) with frame-time logging.
4. **Skirmish** with an AI, 10-30 minutes, log GL errors and frame times.
5. **Replay determinism** against an x86_64 reference of the same demo.
6. **Multiplayer** against the BAR server once version identity is pinned.

Every step records measured values; no step is marked passed from a build log.

---

## 13. Device-dependent uncertainties

- Whether a GLES 3.2 compatibility layer can faithfully reproduce every BAR rendering feature (clip planes, line width, logic op). **[device]**
- Real performance of that layer on Mali-G720. **[device]**
- Whether a patched Zink that emulates the missing Vulkan features is viable. **[device]**
- Sustained thermal and battery behavior. **[device]**
- Real memory ceiling for a large BAR match (8 GB vs 12 GB). **[device]**
- The Poco's actual page size (16 KB vs 4 KB). **[device]**
- Actual frame rates and simulation speed. **[device]**
