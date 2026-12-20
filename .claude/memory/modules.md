# Modules & Key Files — PrismView

## Top-Level Layout

- `CMakeLists.txt` — Root CMake config (C++17, Qt 6.5+, `QTP0001`/`QTP0004` NEW, imports `pv_core.dll` + implib, adds `engine/`, `app/`, optional `tests/`).
- `build.ps1` — Runs `scripts/generate_theme.py`, builds Rust `pv_core`, configures/builds CMake+Ninja, optionally runs Rust/C++/Python tests.
- `run.bat` — Rebuilds via `build.ps1`, sets Qt/MinGW `PATH`, launches `build\bin\PrismView.exe` forwarding CLI args.
- `scripts/check_env.ps1` — Prints availability of Rust, CMake, Ninja, MinGW, Qt 6.12.1, Python, Git.
- `scripts/generate_theme.py` — Stdlib Python generator converting `app/themes/prism_dark.json` into `app/qml/Theme.qml` (singleton) and `engine/include/pv_theme_tokens.h` (pure C99 header).

## `core/` (Rust Core Library)

- `core/Cargo.toml` — Crate `pv_core` v0.1.0, `crate-type = ["cdylib", "rlib"]`, zero external dependencies.
- `core/include/pv_core.h` — Public C ABI (`PvStatus`, `PvModelFormat`, `PvFileProbe`, `pv_probe_file`, `pv_generation_*`, `pv_recent_*`, `pv_format_bytes`, `pv_resolve_relative_path`, free helpers).
- `core/src/lib.rs` — Implementation + 9 unit tests (magic-byte/ext detection, 2 GiB cap, GLB/binary STL header checks, FBX planned-format status, recent files ring capped at 10).

## `engine/` (C++17 Rendering & Asset Library)

- `engine/CMakeLists.txt` — Static library `pv_engine` linking Qt6 modules and `pv_core`.
- `engine/include/MathTypes.h` — Independent `Vec2`, `Vec3`, `Vec4`, `Quat` (with slerp), column-major `Mat4`, `AABB`.
- `engine/include/SceneData.h` — `Vertex`, `TextureData`, `MaterialData` (incl. `AlphaMode` Opaque/Mask/Blend + `alphaCutoff`), `MeshData`, `SceneNode`, `AnimationChannel`, `AnimationClip`, `SceneModel` (stats, bounds, `evaluateNodeWorldMatrices`, `clear`).
- `engine/include/CoreBridge.h`, `engine/src/CoreBridge.cpp` — RAII C++ wrapper over `pv_core.h`.
- `engine/include/OrbitCamera.h`, `engine/src/OrbitCamera.cpp` — Orbit, pan, zoom, reset, `fitToBounds`, 6 presets, perspective/ortho matrices.
- `engine/include/ModelLoader.h`, `engine/src/ModelLoader.cpp` — Dispatches via `CoreBridge::probeFile` to binary/ASCII STL, OBJ/MTL, and glTF 2.0/GLB loaders; includes `createProceduralTestCube()`.
- `engine/include/Renderer.h`, `engine/src/Renderer.cpp` — OpenGL 3.3 Core shaders (PBR GGX, solid clay, wireframe, grid/axes), `uploadScene`, `releaseScene`, `render`; backdrop/grid/axis colors sourced from `pv_theme_tokens.h`.
- `engine/include/ViewportItem.h`, `engine/src/ViewportItem.cpp` — `QQuickFramebufferObject` hosting `ViewportFboRenderer` with revision-based scene sync.
- `engine/include/ViewerController.h`, `engine/src/ViewerController.cpp` — QML-facing `QObject` (properties, async load watcher, animation timer, camera & view controls).

## `app/` (Qt 6 / QML Executable)

- `app/CMakeLists.txt` — `qt_add_executable(PrismView)`, `qt_add_qml_module(URI PrismViewApp)` with `Theme.qml` singleton and modular studio components, copies `pv_core.dll` post-build to `build/bin/`.
- `app/main.cpp` — OpenGL 3.3 Core `QSurfaceFormat`, `PrismView` QML type registration, CLI arg support (`--smoke-quit-ms`, optional startup model path).
- `app/themes/prism_dark.json` — Single-source-of-truth design tokens (palette, viewport colors, metrics, typography, motion).
- `app/qml/Theme.qml` — Generated QML singleton exposing design tokens.
- `app/qml/Main.qml` — Frameless custom-chrome shell with 8-direction resize handles, floating viewport HUD pill, parts popover, loading card, status chip, shortcuts, and drag-and-drop.
- `app/qml/CustomTitleBar.qml`, `FloatingPanel.qml`, `StudioButton.qml`, `StudioComboBox.qml`, `StudioSlider.qml`, `InspectorDrawer.qml`, `AnimationDock.qml`, `EmptyStateOverlay.qml`, `ToastBanner.qml` — Bespoke non-Windows dark-studio UI components.
- `app/qml/StudioIcon.qml` — Reusable 24×24 stroke icon (`name`, `size`, `color`); path data is inline in the file and drawn with `QtQuick.Shapes` (no SVG plugin needed). `StudioButton` (`iconName`), `StudioComboBox` (`iconName`) use it.

## `third_party/` & `tests/`

- `third_party/` — `cgltf.h` v1.14 (`LICENSE.cgltf`), `stb_image.h` (`LICENSE.stb_image`).
- `tests/test_engine.cpp` — C++ test executable `pv_tests.exe` (links `pv_engine`, Qt6 Core/Gui).
- `tests/python/generate_test_assets.py` — Generates `animated_cube.glb` (`TurntableSpin`) and `triangle.stl` into a temp directory.
- `tests/python/test_smoke.py` — Pytest suite checking artifacts, running `pv_tests.exe`, and smoke-launching `PrismView.exe --smoke-quit-ms 1200`.
