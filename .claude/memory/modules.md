# Modules & Key Files — PrismView

## Top-Level Layout

- `CMakeLists.txt` — Root CMake config (C++17, Qt 6.5+, `QTP0001`/`QTP0004` NEW, imports `pv_core.dll` + implib, adds `engine/`, `app/`, optional `tests/`).
- `build.ps1` — Runs `scripts/generate_theme.py`, builds Rust `pv_core`, configures/builds CMake+Ninja, optionally runs Rust/C++/Python tests.
- `run.bat` — Rebuilds via `build.ps1`, sets the Qt `PATH`, launches `build\bin\PrismView.exe` forwarding CLI args.
- `scripts/check_env.ps1` — Prints availability of MSVC Rust, CMake, Ninja, `cl`, the Qt MSVC kit, Python, Git.
- `scripts/toolchain.ps1` — Shared setup: Qt path (`PV_QT_DIR` override), Visual Studio dev shell, MSVC Rust.
- `scripts/generate_theme.py` — Stdlib Python generator converting all `app/themes/*.json` presets (`prism_dark`, `midnight_amber`, `prism_light`) into live-switchable `app/qml/Theme.qml` (singleton, guarding `^on[A-Z]`) and `engine/include/pv_theme_tokens.h` (pure C99 defaults from `prism_dark.json`).
- `scripts/package_windows.ps1` — Uses `windeployqt.exe` + MSVC runtime DLL copy to build portable `dist/PrismView/` (ignored by Git).

## `core/` (Rust Core Library)

- `core/Cargo.toml` — Crate `pv_core` v0.1.0, `crate-type = ["cdylib", "rlib"]`, zero external dependencies.
- `core/include/pv_core.h` — Public C ABI (`PvStatus`, `PvModelFormat`, `PvFileProbe`, `pv_probe_file`, `pv_generation_*`, `pv_recent_*`, `pv_format_bytes`, `pv_resolve_relative_path`, free helpers).
- `core/src/lib.rs` — Implementation + 9 unit tests (magic-byte/ext detection, 2 GiB cap, GLB/binary STL header checks, FBX planned-format status, recent files ring capped at 10).

## `engine/` (C++17 Rendering & Asset Library)

- `engine/CMakeLists.txt` — Static library `pv_engine` linking Qt6 modules and `pv_core`.
- `engine/include/MathTypes.h` — Independent `Vec2`, `Vec3`, `Vec4`, `Quat` (with slerp), column-major `Mat4`, `AABB`.
- `engine/include/SceneData.h` — `Vertex` (incl. `joints`/`weights`), `MorphTarget`, `TextureData`, `MaterialData` (`AlphaMode`, `alphaCutoff`), `MeshData`, `SkinData`, `SceneNode`, `AnimationChannel` (TRS + `Weights`), `AnimationClip`, `SceneModel` (`evaluateNodeWorldMatrices`, `evaluateSkinJointMatrices`, `evaluateMorphWeights`, `evaluateMorphedVertices`, `isNodeHidden`, `clear`).
- `engine/include/CoreBridge.h`, `engine/src/CoreBridge.cpp` — RAII C++ wrapper over `pv_core.h`.
- `engine/include/OrbitCamera.h`, `engine/src/OrbitCamera.cpp` — Orbit, `rotateYaw`, pan, zoom, reset, `fitToBounds`, 7 presets (incl. `Bottom`), perspective/ortho matrices.
- `engine/include/ModelLoader.h`, `engine/src/ModelLoader.cpp` — Dispatches via `CoreBridge::probeFile` to STL, OBJ/MTL, glTF 2.0/GLB (skins, morph targets, alphaMode, emissive strength), `FbxLoader`, HDR loader (`stbi_loadf_from_memory`), and `createProceduralTestCube()`.
- `engine/include/FbxLoader.h`, `engine/src/FbxLoader.cpp` — Honest offline stub for `.fbx` via `ufbx` (`PV_HAS_UFBX` compile hook).
- `engine/include/Renderer.h`, `engine/src/Renderer.cpp` — OpenGL 3.3 Core shaders (PBR GGX, Solid, Wireframe, Wireframe Overlay, debug channels, exposure + lighting rig presets + `evaluateLightingRig`, HDR IBL + skybox, soft ground shadow, dynamic morph VBOs, BBox overlay, grid/axes).
- `engine/include/EnvironmentFilter.h`, `engine/src/EnvironmentFilter.cpp` — prefiltered environment, irradiance and BRDF LUT built on HDR upload.
- `engine/include/Accumulator.h`, `engine/src/Accumulator.cpp` — still-camera jittered sample averaging on the viewport framebuffer.
- `engine/include/TriangleOrder.h`, `engine/src/TriangleOrder.cpp` — vertex-cache triangle reorder (Tipsify), run on the load worker thread for every non-Blend mesh; vertices and winding unchanged.
- `engine/include/ShaderCommon.h` — GLSL shared by shaders (AgX, equirect mapping).
- `engine/include/PartSplitter.h`, `engine/src/PartSplitter.cpp` — Part nodes for formats without a hierarchy: STL pieces that share no vertex position become `Part N` (largest first; over 1000 pieces stays whole). OBJ parts come from `o`/`g` names (one mesh per part and material).
- `engine/include/ViewportItem.h`, `engine/src/ViewportItem.cpp` — `QQuickFramebufferObject` hosting `ViewportFboRenderer` with revision-based scene/HDR sync and render-thread PNG/clipboard screenshot capture (incl. transparent BG).
- `engine/include/ViewerController.h`, `engine/src/ViewerController.cpp` — QML-facing `QObject` (properties, async load, turntable timer, animation frame step + A-B loop, morph overrides, unit formatting, `QSettings` INI persistence, screenshot dispatch).

## `app/` (Qt 6 / QML Executable)

- `app/CMakeLists.txt` — `qt_add_executable(PrismView)`, `qt_add_qml_module(URI PrismViewApp)` with `Theme.qml` singleton and modular studio components, copies `pv_core.dll` post-build to `build/bin/`.
- `app/main.cpp` — OpenGL 3.3 Core `QSurfaceFormat`, `PrismView` QML type registration, CLI arg support (`--smoke-quit-ms`, optional startup model path).
- `app/themes/` — `prism_dark.json`, `midnight_amber.json`, `prism_light.json` design-token presets.
- `app/qml/Theme.qml` — Generated live-switchable QML singleton exposing all theme presets.
- `app/qml/Main.qml` — Frameless custom-chrome shell with HUD pill, Turntable / Lighting+HDR / Capture / Parts popovers, `OrientationGizmo`, loading card, status chip, shortcuts, and drag-and-drop.
- `app/qml/CustomTitleBar.qml`, `FloatingPanel.qml`, `StudioButton.qml`, `StudioComboBox.qml`, `StudioSlider.qml`, `InspectorDrawer.qml`, `AnimationDock.qml`, `OrientationGizmo.qml`, `EmptyStateOverlay.qml`, `ToastBanner.qml` — Bespoke studio UI components.
- `app/qml/TitleActions.qml`, `RecentPanel.qml`, `ShortcutsPanel.qml` — title-bar buttons in one tray per action `group` with hover labels (two instances in `CustomTitleBar.qml`: actions with `side: "end"` sit beside the window keys; on narrow windows the wordmark, then the model name, hide; the viewport toolbar keeps only controls that open a menu or sheet), recent files (name over folder), shortcut help in titled two-column groups (built in `Main.qml` with `helpRows(group)`; non-button keys are listed there by hand). `InspectorDrawer` animates `slide`, not `x`, so resizing never drags the closed drawer into view. `Main.qml` `actions` is the single list behind the buttons, their shortcuts and the help rows: add new ones there, with `actionEnabled`/`actionChecked`/`runAction`.
- `app/qml/ComboState.qml` — Singleton (`QT_QML_SINGLETON_TYPE`, registered in `app/CMakeLists.txt`) holding `activeCombo` and `overlay`. `StudioComboBox` reparents its open list into the `comboOverlay` item that `Main.qml` declares last (z 100); that overlay's MouseArea closes the open list on outside presses. Rows and list body consume presses, so selection works from anywhere. The list opens upward when it does not fit below (animation dock) and scrolls if it fits neither way. A row click does not assign `currentIndex` (that would break caller bindings); unbound callers (camera preset) set it in `onActivated`. `StudioSlider` likewise never assigns `value`: it emits `moved(newValue)`. `AnimationDock` is two rows (seek bar over controls) and calls `viewer.setScrubbing` so playback holds while the thumb is pressed.
- `app/qml/StudioIcon.qml` — Reusable 24x24 stroke icon (`name`, `size`, `color`) rendered via `QtQuick.Shapes`.
- `app/qml/components/EdgeDrawer.qml` — Left-edge glass drawer driven by `EdgeHandle` (`beginDrag`/`dragBy`/`endDrag`), SpringAnimation snap; Main.qml wires it to `ViewerController` model facts. Components subfolder is imported with `import "components"`.

## `third_party/` & `tests/`

- `third_party/` — `cgltf.h` v1.14 (`LICENSE.cgltf`), `stb_image.h` (`LICENSE.stb_image`), `ufbx.h`/`ufbx.c` (`LICENSE.ufbx`), `blender/` (partial Blender source, mostly GPL; not built).
- `tests/test_engine.cpp` — C++ test executable `pv_tests.exe` (bridge, camera/Bottom/rotateYaw, OBJ/MTL, STL, GLB alpha/skin/emissive/morph, HDR loader, lighting rig, settings INI round-trip, units, A-B loop, `FbxLoader` stub).
- `tests/python/generate_test_assets.py` — Generates `animated_cube.glb` (`TurntableSpin`) and `triangle.stl` into a temp directory.
- `tests/python/test_smoke.py` — Pytest suite checking artifacts, running `pv_tests.exe`, and smoke-launching `PrismView.exe --smoke-quit-ms 1200`.

## Mesh converter

- `engine/src/MeshConverter*.cpp` — reads OBJ, STL, PLY, glTF, GLB, FBX (and `.blend` through an installed Blender); writes OBJ, STL, PLY, GLB, geometry only.
- `engine/src/ConverterController.cpp` (QML bridge, one worker thread), `app/qml/ConverterWindow.qml`, tests in `tests/test_converter.cpp`.
