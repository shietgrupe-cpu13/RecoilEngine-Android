# Android Dependency Compatibility Matrix

**Repository:** `shietgrupe-cpu13/RecoilEngine-Android`, branch `research/android-port-audit`
**Development foundation (agreed):** upstream `beyond-all-reason/RecoilEngine` master `c0406e7479274274e93872d798e12c84a6dc339c`
**Reference fork baseline:** `a49a8ecc52` (Apple Silicon `main`, preserved)
**Target:** Android 16, `arm64-v8a`, NDK Clang/libc++ (Bionic)

> **Version evidence:** submodules are not checked out in this worktree (only
> gitlinks), so vendored versions are pinned gitlink SHAs from
> `git submodule status`. External versions are the minimums from the CMake find
> modules and `docs/VERSIONS.md`. Licenses are as declared upstream; confirm
> each submodule's `COPYING` before distribution.

---

## 1. Dependency classes (important correction)

A dependency can be needed at three different stages. For `engine-headless`
with `NO_SOUND=ON` they differ substantially:

- **Configure-time:** CMake `find_package` must succeed.
- **Link-time:** a library is on the link line / needed by a target.
- **Runtime:** a shared library or data file must exist on the device.

**Verified correction:** `NO_SOUND=ON` removes OpenAL and Ogg/Vorbis entirely
from the build. `rts/System/Sound/CMakeLists.txt:18-22` selects `no-sound` as
`sound-impl`; lines 26-102 (the OpenAL/Vorbis/SDL-audio target) are inside
`if (NOT NO_SOUND)`. The `no-sound` target links only `Tracy::TracyClient`
(line 15).

### 1.1 `engine-headless` + `NO_SOUND=ON` reality

| Dependency | Configure | Link | Runtime | Notes |
|---|---|---|---|---|
| SDL2 | **Yes** | Headers only | No | `rts/builds/headless/CMakeLists.txt` → `headlessStubs` uses `$<COMPILE_ONLY:SDL2::SDL2>`; `sdlstub.c` supplies the symbols |
| DevIL | **Yes** (`REQUIRED`) | Yes (`engineCommonLibraries`) | No (static) | Root `CMakeLists.txt:319`, `rts/CMakeLists.txt:91` |
| Zlib | **Yes** | Yes | No | `rts/CMakeLists.txt:90-92` |
| OpenGL | **Yes** (`find_package(OpenGL 3.0 REQUIRED)`) | No (headless uses stubs) | No | See §2 |
| libunwind + lzma | **Yes** unless excluded | Yes unless excluded | No | `rts/CMakeLists.txt:113-119` — must be excluded for Android |
| FreeType | **Yes** | Yes (RmlUi/lunasvg) | No | `rts/lib/CMakeLists.txt:211` |
| OpenAL / Ogg / Vorbis | **No** with `NO_SOUND=ON` | No | No | Corrected finding |
| Fontconfig | No (legacy only) | No | No | `rts/builds/legacy/CMakeLists.txt:70-73` |
| EXPAT | No (legacy only) | No | No | legacy:75-78 |
| X11 / Xcursor | No (legacy only) | No | No | legacy:85-89 |
| pr-downloader | Yes | Yes | No | Submodule; needs curl/openssl/zlib |
| RmlUi / lunasvg / assimp / simdjson / fastgltf / fmt / gflags / Lua / luasocket / streflop / sse2neon / nowide / smmalloc / 7zip | Yes | Yes | No | Vendored sources; compile for Android |

**Conclusion:** `NO_SOUND=ON` saves the audio stack, but headless is still not
"dependency-light": it needs Android builds of SDL2 (headers), DevIL, FreeType,
Zlib, pr-downloader and the GL CMake package, and it must be freed from
libunwind/lzma and (for GUI) X11/GLX.

---

## 2. OpenGL / GLX / libunwind CMake blockers (investigated)

### 2.1 `find_package(OpenGL 3.0 REQUIRED)` on Android
**[verified]** CMake 4.4's `FindOpenGL.cmake`:
- On `CMAKE_ANDROID_NDK` it searches `${CMAKE_ANDROID_NDK}/sysroot/usr/include`
  for `EGL/egl.h`, `GLES2/gl2.h`, `GLES3/gl3.h` and the matching NDK libraries
  (lines 373-479).
- The version argument is **not enforced**: `find_package_handle_standard_args`
  is called without `VERSION_VAR` (line 702-703), so `3.0` is ignored.
- Therefore the call should **configure successfully** on Android via
  EGL/GLES, provided the NDK is found. It is not the configure blocker it was
  first assumed to be.
- What does break is code that links `OpenGL::GL`: on Android only
  `OpenGL::EGL`/`GLES2`/`GLES3` exist (no desktop `libGL`). The **legacy/GUI**
  target links `OpenGL::GL` (`rts/builds/legacy/CMakeLists.txt:34`) → link
  failure. The **headless** target does not link `OpenGL::GL`
  (`rts/builds/headless/CMakeLists.txt`), so it is not the blocker there.
  **[needs verification in the actual Android configure log]**

### 2.2 GLX
**[verified]** `rts/lib/glad/CMakeLists.txt` builds `glad.c glad_glx.c` when
`UNIX AND NOT MINGW AND NOT APPLE` → Android. `glad_glx.c` needs GLX.
- The `glad` target is `add_library` without `EXCLUDE_FROM_ALL`, so a default
  `ninja` builds it and **fails**.
- A targeted `ninja engine-headless` may not build `glad` at all (headless uses
  `gladstub.cpp`); this is why "it depends on the target" matters.
- `rts/Rendering/GL/glxHandler.cpp` includes `<glad/glad_glx.h>` only when
  `!HEADLESS && !_WIN32 && !__APPLE__`; headless is safe, GUI Android is not.
- **Fix:** exclude Android from both the glad GLX source and the GLX handler.

### 2.3 libunwind
**[verified]** `rts/CMakeLists.txt:113-119`:
```
if(UNIX AND NOT APPLE AND NOT (CMAKE_SYSTEM_NAME MATCHES "OpenBSD"))
  find_package_static(Libunwind 1.4.0 REQUIRED)
  ...
endif()
```
This **is** a hard configure blocker on Android (no `libunwind.pc`/`libunwind.a`
for apps in the NDK). Must be excluded with an Android branch and the crash
handler replaced.

---

## 3. External libraries that must be cross-built for Android

| Dependency | Required version | Where required | Android ARM64 availability | NDK/Bionic | Link | Patches | Runtime | License | Disable/Replace |
|---|---|---|---|---|---|---|---|---|---|
| **SDL2** | unpinned modern 2.x | root `CMakeLists.txt:317`; legacy:25; headless: `headlessStubs` | Yes: official Android port (SDLActivity + CMake) | Yes | Shared or static | None expected; prefer 2.30+ | Java activity glue | zlib | Not safely disableable for GUI; headless uses `sdlstub.c` |
| **DevIL** | ≥ 1.8.0 | root:319; `rts/CMakeLists.txt:91` | Unmaintained; no official Android build; cross-compile from source | Buildable with NDK if deps are; may need patches | Static preferred | Likely endian/image-lib patches | Image loading | LGPL-2.1 | Could be replaced by a small loader, but IL API is used widely |
| **Fontconfig** | ≥ 2.11 | legacy:70-73 | Buildable | Needs EXPAT + FreeType | Static | Minimal | Font discovery | MIT-style | Could disable `USE_FONTCONFIG` with a bundled font dir |
| **FreeType** | ≥ 2.8.1 | legacy:81-83; `rts/lib/CMakeLists.txt:211` | Yes | Yes | Static | None | Text rendering | FTL or GPLv2 | Not disableable for text |
| **EXPAT** | ≥ 2.2.5 | legacy:75-78 | Yes | Yes | Static | None | XML | MIT | Required (legacy) |
| **OpenAL Soft** | ≥ 1.18.2 | `Sound/CMakeLists.txt:87` | Yes: AAudio/OpenSL ES backends | Yes | Shared/static | None expected | Audio | LGPL-2.0+ | `NO_SOUND=ON` removes it |
| **Ogg / Vorbis / Vorbisfile** | Ogg 1.3.4 | Sound:89 | Yes | Yes | Static | None | Music decode | BSD-3 | Removed with `NO_SOUND` |
| **libunwind** | ≥ 1.4.0 | `rts/CMakeLists.txt:113-118` | **Not app-linkable from NDK** | No | n/a | n/a | Crash unwinding | MIT | **Replace** with Android crash handler (`<unwind.h>` or log-only) |
| **lzma** | any | `rts/CMakeLists.txt:116` | Buildable from xz; not in NDK | If built | Static | None | 7z compression | Public domain/0BSD-ish | Could use the 7zip SDK already vendored |
| **Zlib** | ≥ 1.2.7 | `rts/CMakeLists.txt:90` | Yes (NDK ships zlib or build it) | Yes | Static/shared | None | Compression | zlib | Required |
| **X11 / Xcursor** | n/a | legacy:85-89 | **Does not exist on Android** | No | n/a | n/a | Window/cursor | MIT | **Must be skipped** |
| **OpenGL** | ≥ 3.0 | legacy:34; headless CMake | Android has EGL/GLES, no desktop GL | n/a | n/a | n/a | Rendering | n/a | GUI: bundled Mesa Zink; headless: stubs |
| **Mesa (Zink + Android WSI)** | separate Android build | macOS pin `8f272b1` does not apply | Must build for Android (Meson/NDK) | If Mesa supports it | Shared (`libEGL.so`, GL-named libs) | Android-specific; not the macOS KosmicKrisp patches | Rendering | MIT | Only alternative is a GLES rewrite |
| **Vulkan loader** | system | Android | `libvulkan.so` provided | Yes | System | None | Zink backend | Khronos | Not bundled |
| **Mali Vulkan driver** | device | Poco X7 Pro | Vendor driver on device | n/a | System | None | Zink backend | Vendor | Cannot replace |
| **gl4es** (research only) | latest | GLES compatibility shim | Yes (Android is a listed platform) | Yes | Static/shared | None | None | MIT | Only if a hybrid FPE design is pursued; GL 2.x only, no MRT FBO |
| **pr-downloader deps (curl/openssl/zlib)** | submodule `e6510b3d` | `tools/pr-downloader` | Cross-build curl/openssl | Yes | Static | Probably | Content download | GPL-2.0 (pr-downloader) | Could disable and side-load content |

---

## 4. Vendored submodules (source in-tree)

Pinned gitlinks at `a49a8ecc52`. Same pins for streflop and sse2neon as upstream
master (`git ls-tree` comparison).

| Submodule | Pin | Purpose | Android notes | License |
|---|---|---|---|---|
| `rts/lib/streflop` | `570f86fb` | Deterministic FP | Same pin as upstream; NEON path upstream (#2819/#2886); keep `-ffp-contract=off` | fdlibm-derived; check COPYING |
| `rts/lib/sse2neon` | `8721e979` | SSE→NEON | Same pin as upstream; keep `SSE2NEON_PRECISE_*` off | MIT |
| `rts/lib/fmt` | `407c905e` | Formatting | NDK-fine | MIT |
| `rts/lib/gflags` | `33bb3461` | Flags | NDK-fine | BSD-3 |
| `rts/lib/entt` | `e4ccb878` | ECS header-only | Header-only | MIT |
| `rts/lib/cereal` | `d1fcec80` | Serialization header-only | Header-only | BSD-3 |
| `rts/lib/RmlUi` | `2230d1a6` | UI | Needs FreeType; NDK-buildable | MIT |
| `rts/lib/lunasvg` | `f8aabfb4` | SVG | NDK-fine | MIT |
| `rts/lib/fastgltf` | `eebda658` | glTF | C++20; NDK-fine | MIT |
| `rts/lib/simdjson` | `0c0ce1bd` | JSON | ARM64 impl selected (`rts/lib/CMakeLists.txt:158-164`) | Apache-2.0 |
| `rts/lib/nowide` | `de3bb558` | UTF-8 ⇄ wide | Mostly pass-through on Android | BSL-1.0 |
| `rts/lib/mimalloc` | `7b7fca4b` | Allocator (optional) | Supports Android; test 16 KB pages | MIT |
| `rts/lib/tracy` | `5d542dc0` | Profiler (optional) | Disable for the first Android build | BSD-3 |
| `tools/pr-downloader` | `e6510b3d` | Content download | Needs Android curl/openssl | GPL-2.0 |
| `tools/unitsync/python` | `8dfe0bcb` | Python binding | Not needed on Android | LGPL/GPL (unitsync) |
| `AI/Skirmish/BARb` | `7b9339da` | AI | Branch `macos-arm64`; may not be Android-clean | GPL-2.0 (check) |
| `AI/Skirmish/CircuitAI` | `edc74149` | AI | `AI_TYPES=NONE` first | GPL-2.0 (check) |

---

## 5. Vendored, non-submodule libraries

| Library | Source | Android notes | License |
|---|---|---|---|
| **Lua 5.1.4** | `rts/lib/lua` (`patch-lua-5.1.4-2.diff`) | Pure C89; NDK-fine. `LUA_USE_MKSTEMP` on non-Windows (`rts/lib/lua/CMakeLists.txt:54`) | MIT |
| **luasocket** | `rts/lib/luasocket` | Pure C; networking works | MIT |
| **minizip** | `rts/lib/minizip` | Builds against Zlib | zlib |
| **assimp** | `rts/lib/assimp` | C++17; NDK-buildable; has Android JNI IOSystem code | BSD-3 |
| **squish** | `rts/lib/squish` | Pure C++ | MIT |
| **rg-etc1** | `rts/lib/rg-etc1` | Pure C++ | zlib (verify) |
| **xxhash** | `rts/lib/xxhash` | Portable | BSD-2 |
| **asio** | `rts/lib/asio` | Header-only; has `__ANDROID__` handling | BSL-1.0 |
| **sol2** | `rts/lib/sol2` | Header-only | MIT |
| **dr_mp3** | `rts/lib/dr_mp3` | Portable | Public domain/MIT-0 |
| **7zip** | linked as `7zip` (`rts/CMakeLists.txt:92`) | Needs LZMA; Android-buildable | LGPL-ish (check) |
| **glad** | `rts/lib/glad` | **Must not compile `glad_glx.c` on Android** | Generated loader; MIT + Khronos headers |
| **headlessStubs** | `rts/lib/headlessStubs` | `gladstub.cpp` + `sdlstub.c`; SDL2 compile-only | GPL-2.0 (project) |

---

## 6. NDK r28+ and 16 KB pages

- **[docs]** Android 15+ supports 16 KB page devices; Google Play requires
  16 KB support for apps targeting Android 15 (API 35)+ from **2027-02-01**.
- **[docs]** NDK r28+ compiles 16 KB-aligned by default. NDK r27 and lower need
  `-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384` (and
  `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES` for the `PAGE_SIZE` macro behavior).
- **[docs]** `PAGE_SIZE` is undefined on 64-bit ABIs by default on NDK r28+.
  Use `sysconf(_SC_PAGESIZE)`/`getpagesize()`; review custom allocators
  (`smmalloc`, `mimalloc`) for 4 KB assumptions and pool alignment.
- Verify packaged `.so` files with `llvm-readelf -lW` (`LOAD`/`GNU_RELRO`
  alignment ≥ 0x4000) and APK zip alignment with `zipalign -c -P 16 -v 4`.
- The Poco's actual page size is a **[device]** check
  (`adb shell getconf PAGE_SIZE`).

---

## 7. Integration conclusions

1. **Android is a full cross-build environment.** Every external library must
   be built for `arm64-v8a` with the same NDK/STL. Mixing host libraries is the
   most common failure and must be prevented by the toolchain.
2. **`NO_SOUND=ON` removes the audio stack** (OpenAL, Ogg/Vorbis, SDL audio).
3. **Headless is still dependency-bearing:** SDL2 headers, DevIL, FreeType,
   Zlib, pr-downloader, RmlUi, lunasvg; configure needs the OpenGL package
   (succeeds via Android EGL/GLES in CMake 4.4).
4. **Hard removals for Android:** X11/Xcursor (GUI), GLX sources, libunwind +
   lzma.
5. **Graphics is decisive:** the stock Mali Vulkan driver lacks three features
   below Zink's documented GL 2.1 minimum, so Zink is a patched-driver research
   track; the viable direction is a GLES 3.2 compatibility layer
   (see `ANDROID_GRAPHICS_BACKEND_EVALUATION.md`). gl4es is a reference only.
6. **Licensing:** the project is GPL-2.0-or-later. LGPL dependencies (DevIL,
   OpenAL, libunwind if bundled) require dynamic linking or other LGPL
   compliance. BAR game content must not be redistributed in the APK.
