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
- The GPU has no desktop OpenGL; BAR requires desktop GL compatibility
  (`ANDROID_GRAPHICS_BACKEND_EVALUATION.md` §1). **[verified]**
- BAR's hard GL floor is 3.2 + FBO + six legacy ARB extensions in compat mode;
  GL4 is optional. **[source]**
- The engine's Linux topology reader works on Android sysfs in principle.
  **[source]** + **[device]** for the restricted files.

**Corrected findings**
- "Mali supports Vulkan 1.3, so Zink will work" is **not** a valid inference.
  Vulkan version support does not prove the specific features Zink needs
  (geometry shader, transform feedback, robustness2, maintenance extensions) or
  correct behavior under Zink's usage. This must be probed. **[corrected]**
- Zink remains the primary *experimental* route, not a proven solution. 
  **[corrected]**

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

- Android 15+ devices may use 16 KB pages; Play requires compatibility for apps
  targeting Android 15+. Android 16 continues. **[vendor/needs verification]**
- NDK r27 added flexible page-size support; NDK r28 is expected to default
  arm64 shared libraries to 16 KB alignment. Verify with the pinned NDK and
  `llvm-readelf -lW` (`LOAD` alignment ≥ 0x4000). **[device]**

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

- Vulkan extension set exposed by the Mali driver on Android 16. **[device]**
- Whether Zink exposes a 4.x compatibility context on Mali. **[device]**
- Sustained thermal and battery behavior. **[device]**
- Real memory ceiling for a large BAR match (8 GB vs 12 GB). **[device]**
- 16 KB page-size support and APK toolchain setting. **[device]**
- Actual frame rates and simulation speed. **[device]**
