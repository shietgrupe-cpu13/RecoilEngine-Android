# Android Next Task

## Immediate milestone: build and run SDL/EGL probe

The probe source and workflow are now present under `android/sdl-probe/` and
`.github/workflows/android-sdl-probe.yml`. SDL 2.30.11 Android sources are
checked out at immutable commit `fa24d868ac2f8fd558e4e914c9863411245db8fd`
only in CI. This patch has not compiled yet. Run the single Actions workflow
for the current source commit, inspect any failed stage's relevant diagnostics,
and allow at most one corrective retry.

Initial run `49077732750` stopped in Gradle setup because the pinned SDL checkout
contains an unused wrapper JAR that the Gradle action rejects. The workflow
now removes that template JAR before setup; the next push is the one corrective
build attempt.

After Actions uploads the APK, install it on the connected Poco X7 Pro and
capture:

- Whether SDL creates an Android native window and GLES context.
- Actual `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION`, and GL extensions.
- SDL lifecycle behavior across pause, resume, focus loss, and surface recreation.
- Install, launch, context creation, and clean shutdown evidence from the device.

This probe establishes Android SDL/EGL viability only if the device actually
creates the requested GLES 3.2 context. It does not claim that Recoil's desktop
OpenGL renderer works on GLES.

## Renderer decision after the probe

Use the actual context output and a complete inventory of Recoil's GL 4.x
compatibility calls to estimate a GLES renderer adaptation. The Poco's stock
Mali Vulkan driver lacks three Vulkan features Mesa Zink requires even for its
OpenGL 2.1 level, so do not spend the next milestone packaging Zink for that
stock driver without new capability evidence. Keep Zink as a conditional path
only if a suitable Vulkan driver passes Mesa's Zink profile checker.

After the probe, integrate engine SDL lifecycle changes, determine the renderer
path, then proceed to APK packaging, input, storage, audio, content loading,
simulation synchronization, and multiplayer validation.
