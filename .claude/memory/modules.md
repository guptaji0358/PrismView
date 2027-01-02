# Modules & Key Files — PrismView

## Top-Level Layout

All source lives under `scripts/` (same shape as the sibling projects Dockly and Motiva); build output goes to `out/` (`out/build`, `out/dist`).
All source lives under `scripts/` (same shape as the sibling projects Dockly and Motiva); build output goes to `out/` (`out/build`, `out/dist`). Root holds only `CMakeLists.txt`, `run.bat`, `CLAUDE.md`, `docs/`, `third_party/`, `website/`.

- `CMakeLists.txt` — Root CMake config (C++17, Qt 6.5+, `QTP0001`/`QTP0004` NEW, imports `pv_core.dll` + implib, adds `scripts/Cpp`, `scripts/Qml`, optional `scripts/Tests`).
- `scripts/PowerShell/build.ps1` — Runs `scripts/Python/generate_theme.py`, builds Rust `pv_core`, configures/builds CMake+Ninja, optionally runs Rust/C++/Python tests.
- `run.bat` — Rebuilds via `scripts/PowerShell/build.ps1`, sets the Qt `PATH`, launches `out\build\bin\PrismView.exe` forwarding CLI args.
- `scripts/PowerShell/check_env.ps1` — Prints availability of MSVC Rust, CMake, Ninja, `cl`, the Qt MSVC kit, Python, Git.
- `scripts/PowerShell/toolchain.ps1` — Shared setup: Qt path (`PV_QT_DIR` override), Visual Studio dev shell, MSVC Rust.
- `scripts/Python/generate_theme.py` — Stdlib Python generator converting all `scripts/Themes/*.json` presets (`prism_dark`, `midnight_amber`, `prism_light`) into live-switchable `scripts/Qml/Theme.qml` (singleton, guarding `^on[A-Z]`) and `scripts/Cpp/include/pv_theme_tokens.h` (pure C99 defaults from `prism_dark.json`).
- `scripts/PowerShell/package_windows.ps1` — Uses `windeployqt.exe` + MSVC runtime DLL copy to build portable `out/dist/PrismView/` (ignored by Git).

## `scripts/Rust/` (Rust Core Library)

- `scripts/Rust/Cargo.toml` — Crate `pv_core` v0.1.0, `crate-type = ["cdylib", "rlib"]`, zero external dependencies.
- `scripts/Rust/include/pv_core.h` — Public C ABI (`PvStatus`, `PvModelFormat`, `PvFileProbe`, `pv_probe_file`, `pv_generation_*`, `pv_recent_*`, `pv_format_bytes`, `pv_resolve_relative_path`, free helpers).
- `scripts/Rust/src/lib.rs` — Implementation + 9 unit tests (magic-byte/ext detection, 2 GiB cap, GLB/binary STL header checks, FBX planned-format status, recent files ring capped at 10).

- `scripts/Rust/src/mesh/` (2027-01-02) — OBJ (multi-threaded), STL and PLY readers behind `pv_mesh_read` / `pv_mesh_free`; `MeshConverterRead.cpp` copies the arrays into `FlatMesh`. Used by the converter's STL/PLY output and the viewer's PLY load.

## `scripts/Cpp/` (C++17 Rendering & Asset Library; `main/` is the executable entry point)

- `scripts/Cpp/CMakeLists.txt` — Static library `pv_engine` linking Qt6 modules and `pv_core`.
- `scripts/Cpp/include/MathTypes.h` — Independent `Vec2`, `Vec3`, `Vec4`, `Quat` (with slerp), column-major `Mat4`, `AABB`.
- `scripts/Cpp/include/SceneData.h` — `Vertex` (incl. `joints`/`weights`), `MorphTarget`, `TextureData`, `MaterialData` (`AlphaMode`, `alphaCutoff`), `MeshData`, `SkinData`, `SceneNode`, `AnimationChannel` (TRS + `Weights`), `AnimationClip`, `SceneModel` (`evaluateNodeWorldMatrices`, `evaluateSkinJointMatrices`, `evaluateMorphWeights`, `evaluateMorphedVertices`, `isNodeHidden`, `clear`).
- `scripts/Cpp/include/CoreBridge.h`, `scripts/Cpp/src/CoreBridge.cpp` — RAII C++ wrapper over `pv_core.h`.
- `scripts/Cpp/include/OrbitCamera.h`, `scripts/Cpp/src/OrbitCamera.cpp` — Orbit, `rotateYaw`, pan, zoom, reset, `fitToBounds`, 7 presets (incl. `Bottom`), perspective/ortho matrices.
- `scripts/Cpp/include/ModelLoader.h`, `scripts/Cpp/src/ModelLoader.cpp` — Dispatches via `CoreBridge::probeFile` to STL, OBJ/MTL, glTF 2.0/GLB (skins, morph targets, alphaMode, emissive strength), `FbxLoader`, HDR loader (`stbi_loadf_from_memory`), and `createProceduralTestCube()`.
- `scripts/Cpp/include/FbxLoader.h`, `scripts/Cpp/src/FbxLoader.cpp` — Honest offline stub for `.fbx` via `ufbx` (`PV_HAS_UFBX` compile hook).
- `scripts/Cpp/include/ModelFormats.h` — the extension lists (native / Assimp / Blender); `lib.rs` keeps a copy and `testAssimpFormats` checks they agree. `ModelFormatFilters.h` builds the dialog filters from them.
- `scripts/Cpp/src/AssimpLoader.cpp`, `AssimpMaterials.cpp`, `include/AssimpFileSystem.h` — Assimp scene to `SceneModel`; file access is limited to the model folder.
- `scripts/Cpp/src/BlenderExport.cpp` — headless Blender to GLB, used by the viewer and the converter.
- `scripts/Cpp/include/Renderer.h`, `scripts/Cpp/src/Renderer.cpp` — OpenGL 3.3 Core shaders (PBR GGX, Solid, Wireframe, Wireframe Overlay, debug channels, exposure + lighting rig presets + `evaluateLightingRig`, HDR IBL + skybox, soft ground shadow, dynamic morph VBOs, BBox overlay, grid/axes).
- `scripts/Cpp/include/EnvironmentFilter.h`, `scripts/Cpp/src/EnvironmentFilter.cpp` — prefiltered environment, irradiance and BRDF LUT built on HDR upload.
- `scripts/Cpp/include/Accumulator.h`, `scripts/Cpp/src/Accumulator.cpp` — still-camera jittered sample averaging on the viewport framebuffer.
- `scripts/Cpp/include/TriangleOrder.h`, `scripts/Cpp/src/TriangleOrder.cpp` — vertex-cache triangle reorder (Tipsify), run on the load worker thread for every non-Blend mesh; vertices and winding unchanged.
- `scripts/Cpp/include/Picking.h`, `scripts/Cpp/src/Picking.cpp` — camera ray, point projection, section plane and CPU surface picking; used by the measure tool (`scripts/Qml/MeasureOverlay.qml`) and the renderer's `uClipPlane`.
- `scripts/Cpp/include/ShaderCommon.h` — GLSL shared by shaders (AgX, equirect mapping).
- `scripts/Cpp/include/PartSplitter.h`, `scripts/Cpp/src/PartSplitter.cpp` — Part nodes for formats without a hierarchy: STL pieces that share no vertex position become `Part N` (largest first; over 1000 pieces stays whole). OBJ parts come from `o`/`g` names (one mesh per part and material).
- `scripts/Cpp/include/ViewportItem.h`, `scripts/Cpp/src/ViewportItem.cpp` — `QQuickFramebufferObject` hosting `ViewportFboRenderer` with revision-based scene/HDR sync and render-thread PNG/clipboard screenshot capture (incl. transparent BG).
- `scripts/Cpp/include/ViewerController.h`, `scripts/Cpp/src/ViewerController.cpp` — QML-facing `QObject` (properties, async load, turntable timer, animation frame step + A-B loop, morph overrides, unit formatting, `QSettings` INI persistence, screenshot dispatch).

## `scripts/Qml/`, `scripts/Themes/`, `scripts/Resources/` (Qt 6 / QML Executable)

- `scripts/Qml/CMakeLists.txt` — `qt_add_executable(PrismView)`, `qt_add_qml_module(URI PrismViewApp)` with `Theme.qml` singleton and modular studio components, copies `pv_core.dll` post-build to `out/build/bin/`.
- `scripts/Cpp/main/main.cpp` — OpenGL 3.3 Core `QSurfaceFormat`, `PrismView` QML type registration, CLI arg support (`--smoke-quit-ms`, optional startup model path).
- `scripts/Themes/` — `prism_dark.json`, `midnight_amber.json`, `prism_light.json` design-token presets.
- `scripts/Qml/Theme.qml` — Generated live-switchable QML singleton exposing all theme presets.
- `scripts/Qml/Main.qml` — Frameless custom-chrome shell with HUD pill, Turntable / Lighting+HDR / Capture / Parts popovers, `OrientationGizmo`, loading card, status chip, shortcuts, and drag-and-drop.
- `scripts/Qml/CustomTitleBar.qml`, `FloatingPanel.qml`, `StudioButton.qml`, `StudioComboBox.qml`, `StudioSlider.qml`, `InspectorDrawer.qml`, `AnimationDock.qml`, `OrientationGizmo.qml`, `EmptyStateOverlay.qml`, `ToastBanner.qml` — Bespoke studio UI components.
- `scripts/Qml/TitleActions.qml`, `RecentPanel.qml`, `ShortcutsPanel.qml` — title-bar buttons in one tray per action `group` with hover labels (two instances in `CustomTitleBar.qml`: actions with `side: "end"` sit beside the window keys; on narrow windows the wordmark, then the model name, hide; the viewport toolbar keeps only controls that open a menu or sheet), recent files (name over folder), shortcut help in titled two-column groups (built in `Main.qml` with `helpRows(group)`; non-button keys are listed there by hand). `InspectorDrawer` animates `slide`, not `x`, so resizing never drags the closed drawer into view. `Main.qml` `actions` is the single list behind the buttons, their shortcuts and the help rows: add new ones there, with `actionEnabled`/`actionChecked`/`runAction`.
- `scripts/Qml/ComboState.qml` — Singleton (`QT_QML_SINGLETON_TYPE`, registered in `scripts/Qml/CMakeLists.txt`) holding `activeCombo` and `overlay`. `StudioComboBox` reparents its open list into the `comboOverlay` item that `Main.qml` declares last (z 100); that overlay's MouseArea closes the open list on outside presses. Rows and list body consume presses, so selection works from anywhere. The list opens upward when it does not fit below (animation dock) and scrolls if it fits neither way. A row click does not assign `currentIndex` (that would break caller bindings); unbound callers (camera preset) set it in `onActivated`. `StudioSlider` likewise never assigns `value`: it emits `moved(newValue)`. `AnimationDock` is two rows (seek bar over controls) and calls `viewer.setScrubbing` so playback holds while the thumb is pressed.
- `scripts/Qml/StudioIcon.qml` — Reusable 24x24 stroke icon (`name`, `size`, `color`) rendered via `QtQuick.Shapes`.
- `scripts/Qml/FileIcons.js` — Extensions that have a file-type icon in `scripts/Resources/filetypes/`. Icons come from `scripts/Python/generate_icons.py` (fixed palette; `.blend` icon is hand-made); a new one also needs `app_resources.qrc` and this list.
- `scripts/Qml/components/EdgeDrawer.qml` — Left-edge glass drawer driven by `EdgeHandle` (`beginDrag`/`dragBy`/`endDrag`), SpringAnimation snap; Main.qml wires it to `ViewerController` model facts. Components subfolder is imported with `import "components"`.

## `third_party/` & `scripts/Tests/`

- `scripts/Cpp/src/GltfDraco.cpp` — decodes Draco primitives and repoints their accessors at the decoded data, so `loadGltf` reads them unchanged.
- `third_party/draco/` — vendored Draco 1.5.9 source (Apache-2.0), built as a static library by the root `CMakeLists.txt`.
- `third_party/assimp/` — Assimp 6.0.6 source (BSD-3-Clause; tests, tools, samples and docs left out), static, importers chosen in the root `CMakeLists.txt`, exporters only for the converter.
- `third_party/` — `cgltf.h` v1.14 (`LICENSE.cgltf`), `stb_image.h` (`LICENSE.stb_image`), `ufbx.h`/`ufbx.c` (`LICENSE.ufbx`), `blender/` (partial Blender source, mostly GPL; not built).
- `scripts/Tests/test_engine.cpp` — C++ test executable `pv_tests.exe` (bridge, camera/Bottom/rotateYaw, OBJ/MTL, STL, GLB alpha/skin/emissive/morph, HDR loader, lighting rig, settings INI round-trip, units, A-B loop, `FbxLoader` stub).
- `scripts/Tests/python/generate_test_assets.py` — Generates `animated_cube.glb` (`TurntableSpin`) and `triangle.stl` into a temp directory.
- `scripts/Tests/python/test_smoke.py` — Pytest suite checking artifacts, running `pv_tests.exe`, and smoke-launching `PrismView.exe --smoke-quit-ms 1200`.

## Mesh converter

- `scripts/Cpp/src/ConvertBatch.cpp` — runs "convert to all formats" in parallel (worker count limited by free memory), keeps LWO/LWS and IRR/IRRMESH pairs on one thread, and writes all Blender formats in one Blender run (`convertTogetherWithBlender`). `publishStaged` is mutex-guarded because formats share `<name>_textures/`.

- `scripts/Cpp/src/MeshConverter*.cpp` — routes by format. STL/PLY output: own readers and writers, geometry only. OBJ, glTF, GLB, FBX, DAE, 3DS, 3MF, X3D: `SceneConvert.cpp` (Assimp import and export; materials, textures, animation as far as the format allows; texture files go to `<name>_textures/`). USD, USDZ, Alembic, BLEND, and FBX when Blender is found: headless Blender.
- `scripts/Cpp/src/Export*.cpp` (`ExportModel.h`) — own writers for every readable format Assimp cannot export, fed by `toExportModel` in `SceneConvert.cpp`; each matches the Assimp reader's axes and winding. `testExtraOutputsRoundTrip` reads every output back.
- `SceneConvert.cpp` works around Assimp exporter bugs: Collada needs equal key counts; 3MF reads only root children.
- `scripts/Cpp/src/ConverterController.cpp` (QML bridge, one worker thread), `scripts/Qml/ConverterWindow.qml` (frameless, own title bar; pop-ups use `StudioDialog.qml`), tests in `scripts/Tests/test_converter.cpp`.
