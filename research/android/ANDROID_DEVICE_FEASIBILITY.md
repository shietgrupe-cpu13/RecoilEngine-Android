# Android Device Feasibility — Poco X7 Pro

**Target device:** Poco X7 Pro
**SoC:** MediaTek Dimensity 8400-Ultra
**GPU:** Arm Mali-G720
**OS target:** Android 16 (API 36)
**ABI:** `arm64-v8a`

> **Evidence classification**
> - **[vendor]** = manufacturer/Arm published specification.
> - **[source]** = derived from the engine source in this worktree.
> - **[estimate]** = engineering estimate, not a measurement.
> - **[measure]** = must be obtained on the actual device; not yet available.
>
> No benchmark numbers in this document are measured. Nothing here claims
> successful device execution.

---

## 1. Hardware profile

| Component | Specification | Class |
|---|---|---|
| SoC | MediaTek Dimensity 8400-Ultra, 4 nm | [vendor] |
| CPU | 8 cores: 1× Cortex-A725 @ 3.25 GHz, 3× Cortex-A725 @ 3.0 GHz, 4× Cortex-A520 @ 2.1 GHz | [vendor] |
| GPU | Arm Mali-G720 MC7 | [vendor] |
| GPU API support | Vulkan 1.3+ and OpenGL ES 3.2 (no desktop GL) | [vendor] |
| Memory | 8 GB or 12 GB LPDDR5X | [vendor] |
| Storage | UFS 4.0 | [vendor] |
| Display | 6.67" AMOLED, 120 Hz, ~1.5K (2712×1220) | [vendor] |
| OS | Android 16 on this target (shipped with an earlier release, updated) | [vendor] |

Exact clocks, driver version and Vulkan extension list must be read from
`/proc/cpuinfo`, `dumpsys SurfaceFlinger`, and a `vulkaninfo`-style probe on the
device. **[measure]**

---

## 2. CPU scheduling and heterogeneous cores

- Android uses a heterogeneous 1+3+4 topology. The scheduler (EAS) already
  balances tasks; heavy pinning from the app can backfire.
- **[source]** The engine reads Linux sysfs topology
  (`rts/System/Platform/Linux/CpuTopology.cpp:36,105,199-306`) and classifies
  ARM efficiency/performance cores by cache size (`detect_arm_core_types`,
  line 335). On this SoC the prime core and the three A725 cores may look
  identical by cache size, so the classification will be approximate.
- **[source]** `Threading::SetAffinity` uses `sched_setaffinity`
  (`rts/System/Platform/Threading.cpp:275-311`). Android restricts the allowed
  CPU set; failures are handled but should not be retried in a loop.
- **Recommendation:** default to no hard pinning on Android; expose the
  engine's existing thread-count knobs and measure.

---

## 3. GPU and graphics feasibility

- The Mali-G720 exposes **Vulkan 1.3** and **GLES 3.2**, not desktop
  OpenGL. BAR needs a desktop-GL compatibility surface
  (`ANDROID_GRAPHICS_BACKEND_EVALUATION.md`), so the feasible path is
  **Mesa Zink over the Mali Vulkan driver**.
- The critical unknowns are the Vulkan extension set and the correctness of
  Zink's compatibility-profile emulation on Mali. These are **[measure]** items,
  obtainable with a probe APK before committing to the port.
- The display is ~1.5K; default render resolution should be reduced on first
  bring-up (e.g. half resolution) and scaled up after measurement.

---

## 4. Memory pressure

- BAR loads the game archive, map, unit models/textures, Lua state, and the
  simulation. A large RTS match can use several GB. On 8 GB devices Android's
  low-memory killer is a real risk when the app is backgrounded.
- **[source]** The engine has its own allocators (`smmalloc`, optional
  mimalloc, `MemPoolTypes`) and a content-addressed VFS cache. Memory-mapped
  archives help, but Android's per-app heap limits differ from desktop.
- Mitigations: `largeHeap="true"` in the manifest, aggressive texture/LOD
  settings, smaller map/skirmish defaults, and releasing caches on
  `onTrimMemory`/pause. **[estimate]**

---

## 5. Thermal throttling

- A phone cannot sustain desktop-class RTS load. The simulation is CPU-bound and
  the Zink/GPU path adds GPU load. Sustained clock drops are expected after
  minutes of heavy play. **[estimate]**
- Mitigations: frame cap, reduced shadow/terrain effects, lower particle counts,
  and simulation speed options. Measure with `dumpsys thermalservice` and the
  device's thermal zones. **[measure]**

---

## 6. Simulation performance

- BAR lockstep simulation cost scales with unit count, pathfinding, and Lua
  gadget work. The A725 cores are modern and fast, but a phone has a far smaller
  sustained power budget than a desktop.
- **[estimate]** Skirmish-size games (tens of units) should be viable; large
  8-player team games with thousands of units may run at reduced simulation
  speed or need settings changes. This is an estimate only.
- Determinism is non-negotiable: performance work must not change synced
  arithmetic (no fast-math, no FMA contraction; see
  `docs/PORTING_PRINCIPLES.md` rule 3).

---

## 7. Rendering bottlenecks

- Zink adds a translation layer; Mali Vulkan is tuned for GLES-style workloads.
  Draw-call overhead and shader translation are the likely costs.
  **[estimate]**
- BAR's heaviest render costs are unit models/instancing, shadows, terrain,
  particles and post-processing. The fork's LuaVAO primitive-restart fix
  (`e34e563829`) and Zink-oriented GL fixes are relevant.
- Rendering resolution on a 120 Hz panel must be decoupled from panel refresh;
  the engine already has a frame limiter/vsync setting.

---

## 8. Mobile-specific optimization candidates

| Area | Candidate | Status |
|---|---|---|
| Resolution | Dynamic resolution / render-scale | Engine has window resolution settings; a scale knob is needed |
| Shadows | Disable or lower shadow map size | Existing config |
| Terrain | Lower LOD / detail | Existing config |
| Particles | Reduce particle budget | Existing config |
| Post-processing | Disable on mobile | Existing config |
| Texture memory | Texture compression (ETC1/ETC2 already vendored: `rg-etc1`, `squish`) | Reuse |
| Draw calls | Instancing/visibility sorting | Existing engine features |
| Threading | Worker thread count sized to A725 cores | Existing config, needs measurement |
| Audio | OpenAL Soft AAudio backend | New backend config |

---

## 9. Audio and lifecycle

- OpenAL Soft must be built with an Android backend (AAudio preferred on
  Android 16, OpenSL ES fallback). SDL audio is also an option.
- Audio focus loss, phone calls, and background pauses must be handled by the
  Activity glue.
- The app must survive `onPause`/surface destruction; the engine's GL context
  and window must be recreated, not assumed persistent.

---

## 10. Validation strategy

1. **Probe APK** (no engine): Vulkan device/extension dump, EGL context probe,
   `glGetString` through Zink, CPU topology dump, `getconf PAGE_SIZE`.
2. **Headless engine** on device via `adb shell` (executable) or a minimal
   Activity: VFS init, Lua load, short simulated run, clean exit.
3. **Menu render** (RmlUi) with frame time logging.
4. **Skirmish** with an AI, 10-30 minutes, log GL errors and frame times.
5. **Replay determinism** against an x86_64 reference of the same demo.
6. **Multiplayer** against the BAR public server once version identity is
   pinned.

Every step records measured values; no step is marked passed from a build log.

---

## 11. Outstanding uncertainties

- Vulkan extension set actually exposed by the Mali driver on Android 16
  **[measure]**.
- Whether Zink exposes a 4.x compatibility context on Mali **[measure]**.
- Sustained thermal and battery behavior **[measure]**.
- Real memory ceiling for a large BAR match on 8 GB vs 12 GB **[measure]**.
- 16 KB page-size support on the device and the APK toolchain setting
  **[measure]**.
