# Android Dependency Compatibility Matrix

**Repository:** `shietgrupe-cpu13/RecoilEngine-Android`, branch `research/android-port-audit`
**Baseline:** `a49a8ecc52`
**Target:** Android 16, `arm64-v8a`, NDK Clang/libc++, Bionic

> **Version evidence note:** git submodules are *not* checked out in this
> worktree (only gitlinks). Vendored-submodule versions below are the pinned
> gitlink SHAs from `git submodule status`; external library versions are the
> minimums enforced by the CMake find modules and the pins recorded in
> `docs/VERSIONS.md`. Exact submodule tags must be read from each submodule's
> own repository when it is initialized. Licenses are stated as declared by the
> upstream project and must be confirmed from each submodule's `COPYING`/
> `LICENSE` before distribution.

---

## 1. External libraries that must be cross-built for Android

These are resolved by CMake `find_package`/`find_library` today and **cannot** be
taken from a desktop host. Each needs an NDK build (or a vetted Android port).

| Dependency | Required version | Where required | Android ARM64 availability | NDK/Bionic | Link | Patches | Runtime | License | Disable/Replace |
|---|---|---|---|---|---|---|---|---|---|
| **SDL2** | unpinned (any modern 2.x) | root `CMakeLists.txt:317`; `rts/builds/legacy`:25 | Yes: SDL2 has an official Android port (SDLActivity + CMake) | Yes (official) | Shared (`libSDL2.so`) or static | None expected; use SDL 2.30+ for Android 14+ fixes | Java activity glue | zlib | Not safely disableable for GUI; headless uses `sdlstub.c` |
| **DevIL (IL/ILU/ILUT)** | ≥ 1.8.0 | root `CMakeLists.txt:319`; `rts/CMakeLists.txt:91` | Unmaintained upstream; no official Android build. Must cross-compile from source (CMake) | Buildable with NDK if its deps are; may need patches | Static preferred | Likely endian/`libpng`/`jpeg` patches | Image loading | LGPL-2.1 | Could be replaced by a small image loader, but engine uses IL API widely |
| **Fontconfig** | ≥ 2.11 | `rts/builds/legacy`:70-73 | Buildable; used by RmlUi/engine text | Requires EXPAT + FreeType | Static | Minimal | Font discovery | MIT-style (fontconfig) | Could disable with `USE_FONTCONFIG` off if a bundled font dir is used |
| **FreeType** | ≥ 2.8.1 | legacy:81-83; `rts/lib/CMakeLists.txt:211` | Yes, builds cleanly with NDK | Yes | Static | None | Font rasterization | FTL or GPLv2 | Not disableable for text |
| **EXPAT** | ≥ 2.2.5 | legacy:75-78 (non-Windows) | Yes, builds with NDK | Yes | Static | None | XML parsing | MIT | Required |
| **OpenAL (Soft)** | ≥ 1.18.2 | `rts/System/Sound/CMakeLists.txt:87` | Yes: OpenAL Soft has Android/AAudio/OpenSL backends | Yes | Shared/static | None expected | Audio output | LGPL-2.0+ | `NO_SOUND` exists for headless |
| **Ogg / Vorbis / Vorbisfile** | Ogg 1.3.4 | Sound CMake:89 | Yes, build with NDK | Yes | Static | None | Music decoding | BSD-3 | Not disableable if sound on |
| **libunwind** | ≥ 1.4.0 | `rts/CMakeLists.txt:113-118` | **Not available as an app-linkable NDK library** | No | n/a | n/a | Crash unwinding | MIT | **Replace**: Android crash handler using `<unwind.h>` or log-only |
| **lzma (liblzma)** | any | `rts/CMakeLists.txt:116` | Buildable from xz source; not in NDK | Yes if built | Static | None | Compression (7z archives) | Public domain / 0BSD-ish | Could be replaced by LZMA SDK already in 7zip sources |
| **Zlib** | ≥ 1.2.7 | `rts/CMakeLists.txt:90` | Yes (NDK ships zlib, or build it) | Yes | Static/shared | None | Compression | zlib | Required |
| **X11 / Xcursor** | n/a | legacy:85-89 | **Does not exist on Android** | No | n/a | n/a | Window/cursor | MIT | **Must be skipped** on Android |
| **OpenGL** | ≥ 3.0 | legacy:34; headless CMake | Android has GLES/EGL, not desktop GL | n/a | n/a | n/a | Rendering | n/a | GUI uses bundled Mesa (Zink); headless must not require `libGL` |
| **Mesa (Zink + Android WSI)** | separate Android build | macOS pin `8f272b1` in `docs/VERSIONS.md` does **not** apply | Must be built for Android (Meson/NDK); Zink + Android Vulkan WSI | Yes if Mesa supports the platform | Shared (`libEGL.so`, `libGLESv2.so`-named) | Android-specific, not the macOS KosmicKrisp patches | Rendering | MIT | Only alternative is GLES rewrite |
| **Vulkan loader** | system | Android | Provided by Android (`libvulkan.so`) | Yes | System | None | Zink backend | Khronos | Not bundled |
| **Mali Vulkan driver** | device | Poco X7 Pro | Vendor driver on device | n/a | System | None | Zink backend | Vendor | Cannot replace |
| **pr-downloader deps (curl/openssl/zlib)** | submodule `e6510b3d` | `tools/pr-downloader` | Must cross-build curl/openssl for Android | Yes | Static | Probably | Content download | GPL-2.0 (pr-downloader) | Could disable download and side-load content |

---

## 2. Vendored submodules (source in-tree)

Pinned gitlinks from `git submodule status` at `a49a8ecc52`. All are C/C++
libraries compiled by the engine's CMake; most are platform-neutral and only
need NDK compilation.

| Submodule | Pin | Purpose | Android notes | License |
|---|---|---|---|---|
| `rts/lib/streflop` | `570f86fb` | Deterministic FP | **Same pin as upstream master.** NEON path already upstream (PRs #2819/#2886). Must keep `-ffp-contract=off`. | fdlibm-derived; check submodule COPYING |
| `rts/lib/sse2neon` | `8721e979` | SSE→NEON | **Same pin as upstream.** Keep `SSE2NEON_PRECISE_*` off. | MIT |
| `rts/lib/fmt` | `407c905e` | Formatting | Compiles with NDK | MIT |
| `rts/lib/gflags` | `33bb3461` | Flags | Compiles with NDK | BSD-3 |
| `rts/lib/entt` | `e4ccb878` | ECS header-only | Header-only | MIT |
| `rts/lib/cereal` | `d1fcec80` | Serialization header-only | Header-only | BSD-3 |
| `rts/lib/RmlUi` | `2230d1a6` | UI | Needs FreeType; builds with NDK | MIT |
| `rts/lib/lunasvg` | `f8aabfb4` | SVG | Header/lib, NDK-fine | MIT |
| `rts/lib/fastgltf` | `eebda658` | glTF | C++20; NDK-fine | MIT |
| `rts/lib/simdjson` | `0c0ce1bd` | JSON | ARM64 native implementation selected (`rts/lib/CMakeLists.txt:158-164`) | Apache-2.0 |
| `rts/lib/nowide` | `de3bb558` | UTF-8 ⇄ wide | Windows-oriented; on Android mostly pass-through | BSL-1.0 |
| `rts/lib/mimalloc` | `7b7fca4b` | Allocator (optional `USE_MIMALLOC`) | Supports Android; test on 16 KB pages | MIT |
| `rts/lib/tracy` | `5d542dc0` | Profiler (optional) | Disable for first Android build | BSD-3 |
| `tools/pr-downloader` | `e6510b3d` | Content download | Needs curl/openssl Android builds | GPL-2.0 |
| `tools/unitsync/python` | `8dfe0bcb` | Python binding | Not needed on Android | LGPL/GPL (unitsync) |
| `AI/Skirmish/BARb` | `7b9339da` | AI | Branch `macos-arm64`; may not be Android-clean | GPL-2.0 (check) |
| `AI/Skirmish/CircuitAI` | `edc74149` | AI | Cross-compile later; `AI_TYPES=NONE` first | GPL-2.0 (check) |

---

## 3. Vendored, non-submodule libraries

| Library | Source | Android notes | License |
|---|---|---|---|
| **Lua 5.1.4** | `rts/lib/lua` (patch `patch-lua-5.1.4-2.diff`) | Pure C89; compiles with NDK. `LUA_USE_MKSTEMP` is set on non-Windows (`rts/lib/lua/CMakeLists.txt:54`). | MIT |
| **luasocket** | `rts/lib/luasocket` | Pure C; networking works on Android | MIT |
| **minizip** | `rts/lib/minizip` | Builds against Zlib | zlib |
| **assimp** | `rts/lib/assimp` | C++17; NDK-buildable; Android JNI IOSystem support exists in assimp source | BSD-3 |
| **squish** | `rts/lib/squish` | Pure C++ | MIT |
| **rg-etc1** | `rts/lib/rg-etc1` | Pure C++ | zlib (verify) |
| **xxhash** | `rts/lib/xxhash` | Portable | BSD-2 |
| **asio** | `rts/lib/asio` | Header-only; has `__ANDROID__` handling | BSL-1.0 |
| **sol2** | `rts/lib/sol2` | Header-only | MIT |
| **dr_mp3** | `rts/lib/dr_mp3` | Portable | Public domain/MIT-0 |
| **7zip** | `rts/lib/...` (linked as `7zip` in `rts/CMakeLists.txt:92`) | Needs LZMA; Android-buildable | LGPL-ish (check) |
| **glad** | `rts/lib/glad` | **Must not compile `glad_glx.c` on Android** (`rts/lib/glad/CMakeLists.txt`) | Generated loader; MIT + Khronos headers |
| **headlessStubs** | `rts/lib/headlessStubs` | `gladstub.cpp` + `sdlstub.c`; still links SDL2 compile-only | GPL-2.0 (project) |

---

## 4. Integration conclusions

1. **Android is a full cross-build environment.** Every external library must
   be built for `arm64-v8a` against the same NDK/STL. Mixing host libraries is
   the most common failure mode and must be prevented in the CMake toolchain.
2. **The headless target is not dependency-free.** It still requires
   `find_package(OpenGL 3.0 REQUIRED)` (`rts/builds/headless/CMakeLists.txt`),
   DevIL, SDL2 headers, pr-downloader, RmlUi, lunasvg, and Zlib. The first
   Android milestone must either provide Android builds of these or add
   Android-specific stubbing.
3. **libunwind/lzma/X11 are hard removals** for Android.
4. **Graphics dependency is the decisive one:** either bundle a Mesa Zink
   Android build (see `ANDROID_GRAPHICS_BACKEND_EVALUATION.md`) or accept a GLES
   rewrite.
5. **Licensing:** the project is GPL-2.0-or-later. LGPL dependencies (DevIL,
   OpenAL, libunwind if bundled) require dynamic linking or the other LGPL
   obligations. BAR game content is proprietary/separately licensed and must
   not be redistributed in the APK.
