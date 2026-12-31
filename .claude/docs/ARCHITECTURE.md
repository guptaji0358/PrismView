# Architecture — PrismView

PrismView uses a strictly layered, modular architecture separating safe systems logic (Rust), real-time graphics (C++/OpenGL), desktop UI (Qt 6/QML), and tooling/tests (Python).

## Layer Overview

```text
┌──────────────────────────────────────────────────────────┐
│  Application Layer (Qt 6 / QML — scripts/Qml/)           │
│  Main.qml: Toolbar, ViewportHost, Inspector, AnimBar     │
│  Dropdown lists: ComboState + comboOverlay (top layer)   │
└───────────────────────────┬──────────────────────────────┘
                            │ Q_PROPERTY / Q_INVOKABLE
┌───────────────────────────▼──────────────────────────────┐
│  Controller Layer (C++ — ViewerController)               │
│  Async loading (QtConcurrent), animation timer, state    │
└──────────────┬───────────────────────────┬───────────────┘
               │                           │
┌──────────────▼───────────────┐ ┌─────────▼───────────────┐
│  Rendering Layer (C++ / GL)  │ │  Core Layer (Rust)      │
│  Renderer, OrbitCamera,      │ │  pv_core.dll (C ABI)    │
│  ModelLoader (OBJ/STL/glTF), │ │  Format probe, header   │
│  ViewportItem (QQuickFBO)    │ │  checks, gen tokens,    │
└──────────────────────────────┘ │  recent files, paths    │
                                 └─────────────────────────┘
```

## Key Architectural Decisions

### 1. Rust ↔ C++ Integration via `cdylib` (`pv_core.dll`) and C ABI (`pv_core.h`)
During Stage 0 environment audit we found:
- `rustc` (`x86_64-pc-windows-msvc`, rustup).
- `Qt 6.12.1` (`msvc2022_64`), built with MSVC.

Linking a Rust `cdylib` through a strict `extern "C"` ABI (`scripts/Rust/include/pv_core.h`) with explicit Rust-owned string deallocation (`pv_string_free`, `pv_file_probe_free`) keeps the Rust and C++ runtimes separate while keeping cross-language calls coarse-grained and zero-overhead on the render loop.

### 2. Zero External Cargo Dependencies for `pv_core`
The Rust core currently uses only `std`, ensuring fast, reproducible, offline compilation with minimal supply-chain surface.

### 3. OpenGL 3.3 Core Profile via `QQuickFramebufferObject`
- Runs reliably across desktop GPUs including Intel UHD Graphics.
- Integrates natively into Qt Quick (`QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)`).
- GPU resource ownership stays strictly on the Scene Graph render thread.
- `closeModel()` resets the `std::shared_ptr<SceneModel>` and increments `sceneRevision`, causing `ViewportFboRenderer::render()` to invoke `Renderer::releaseScene()` and delete every VAO, VBO, EBO, and texture handle.

### 4. Blender Reference Study
Blender (`https://github.com/blender/blender`) was researched as an engineering reference:
- Core Blender C/C++ code is **GPL-2.0-or-later**; a partial copy is vendored in `third_party/blender/`, but it is not compiled or linked into PrismView (see [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)).
- `io_scene_gltf2` (**Apache-2.0**) informed conceptual handling of glTF Y-up coordinate conventions, split normals, and metallic-roughness material mapping.
- `mathutils` / `blenlib` informed API conventions for `Vec3`, `Quat`, `Mat4`, and `AABB` in our independent `scripts/Cpp/include/MathTypes.h`.
- Actual file parsing uses permissive MIT / Public Domain libraries (`cgltf.h`, `stb_image.h`) and independent C++ parsers (OBJ/MTL, STL).

### 5. Async Load Cancellation
Every `openModel()` and `closeModel()` request acquires a monotonic generation ID from Rust (`pv_generation_next()`). When a background `QtConcurrent::run` load completes, its result is silently discarded if `out.generation != pv_generation_current()`.

### 6. Strictly Read-Only Viewer Boundary
No mesh editing, sculpting, vertex manipulation, UV editing, rigging, repair, or asset export code exists anywhere in the project. Source files are never modified.
