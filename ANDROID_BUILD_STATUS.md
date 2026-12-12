# Android Build Status

Date: 2026-12-12. Branch `android/arm64`, upstream base `c0406e7479274274e93872d798e12c84a6dc339c`.

Implementation: first Android CMake source-selection and headless guards are present; Android crash handling is a no-stacktrace placeholder. Workflow `.github/workflows/android-headless.yml` requests NDK r28.2, Android API 26, `arm64-v8a`, Ninja, ccache, `NO_SOUND=ON`; it attempts to build external dependencies with vcpkg and then build `engine-headless`, inspect ELF header/dynamic section, and upload logs/artifact with source SHA.

Validation to date: `git diff --check` passed. No CMake configure, compilation, GitHub Actions result, artifact, ELF inspection, Android execution, or independent patch review has succeeded yet. Therefore milestone is incomplete; no successful build claim.
