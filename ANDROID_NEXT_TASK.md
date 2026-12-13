# Android Next Task

## Immediate milestone: map Recoil rendering onto the verified device path

Install the corrected probe APK from Actions run `49079852116` (source commit
`cce080ba404de942c33b07e5ab7349f2c1ea1b3d`, SHA-256
`824c8a7ae1c3567e84b500ade79a9f1914d7687415782ad3e8955ddca8917ea3`) on the
Poco and capture `SDL_PROBE ENGINE_SHADER_FEATURES` and
`SDL_PROBE MULTI_DRAW_INDIRECT_EXTENSION`. The previous run `49079333558` was
installed and found no advertised multi-draw-indirect extension, but its GLES
shader result was invalid because `#version` was not the first line. The
corrected APK install was canceled by Android (`INSTALL_FAILED_USER_RESTRICTED`);
device shader results remain pending.

The standalone SDL2 Android Activity/EGL probe now builds through Actions and
runs on the Poco X7 Pro. The device created GLES 3.2, rendered frames, and
retained a make-current context after background/foreground. This does not
exercise Recoil's renderer.

The stock Mali Vulkan driver lacks three features Mesa requires even for Zink's
minimum OpenGL 2.1 support, so do not spend the next step packaging Zink against
that driver. Inventory the engine's desktop compatibility calls, GL extensions,
fixed-function state, texture targets, and Lua-exposed GL behavior. Map each
required feature to GLES 3.2/core or an available extension and identify the
smallest representative engine frame path. Keep synchronized simulation code
untouched.

The next implementation gate is a CI-built Android graphical engine variant
that creates an SDL window/context and runs a minimal engine GL workload on the
Poco. It is not a playable BAR APK. Use the installed content at
`D:\Games\BAR\Beyond-All-Reason\data` only for later local device validation;
keep it outside the source tree and APK.

## Evidence

- Actions run `49077898755`, source `8275c1ae5a4b43aa2f8bf0834bf2c423ed0e1668`,
  uploaded APK artifact `16661015902`.
- APK SHA-256: `f97fafdf4bb92914a77f6f0b27a426332085842ed68559a9431ae4bd3cb92b06`.
- On-device context: `ARM` / `Mali-G720 MC7` / `OpenGL ES 3.2`; pause/resume
  returned `context_usable=1`.
- Full findings are in `ANDROID_GRAPHICS_RESEARCH.md`.
## Renderer surface warning

A source scan found many desktop compatibility call sites: 45 `glBegin`, 173
`glMatrixMode`, 41 `glPushAttrib`, 39 `glEnableClientState`, 35 `GL_QUADS`, and
110 `glPushMatrix` matches across rendering/game/Lua sources. Recoil defaults
to a desktop GL 3.0 compatibility context. These counts are only an initial
search, but show that a GLES 3.2 context alone is insufficient. Inventory the
call surface and prototype a small representative renderer path before
integrating BAR content or declaring an Android graphical engine.

## Immediate build blocker

Run `49082827884` reached 1,224/1,799 compile actions and failed because `CFontTexture.cpp` referenced `FcConfig` outside `USE_FONTCONFIG` when building Android without Fontconfig. A platform-neutral guard/stub patch is staged for review. After that, make one corrective Actions run; inspect its next compiler or linker diagnostics before expanding the APK work. BAR game files are not needed for this engine build.
