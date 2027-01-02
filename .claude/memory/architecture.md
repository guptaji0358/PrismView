# Architecture — PrismView

## Layer Separation

1. **Application Layer (`scripts/Qml/`):** Qt 6.12 / QML UI (`Main.qml`), entry point (`main.cpp`). Communicates exclusively with `ViewerController` via `Q_PROPERTY` / `Q_INVOKABLE` and embeds `ViewportItem`.
2. **Controller Layer (`ViewerController`):** Coordinates async model loading (`QtConcurrent::run`), animation playback timer (16 ms), camera snapshot, and read-only inspection state exposed to QML.
3. **Rendering & Asset Layer (`scripts/Cpp/`):** C++17 OpenGL 3.3 Core renderer (`Renderer`), `QQuickFramebufferObject` bridge (`ViewportItem`), `OrbitCamera`, `ModelLoader` (OBJ/MTL, STL, glTF/GLB), `SceneData`, and `MathTypes`.
4. **Core Layer (`scripts/Rust/`):** Rust `cdylib` (`pv_core.dll`) with zero external crates (`std` only). Handles file probing, magic-byte/header validation, generation tokens, in-memory recent files, byte formatting, and relative path resolution.
5. **Tooling & Tests (`scripts/Tests/`, `scripts/`):** Python fixture generator, pytest smoke suite, C++ unit/integration tests, and environment check script.

## Key Technical Decisions

### Rust `cdylib` + C ABI (`scripts/Rust/include/pv_core.h`)
- **Why not `staticlib`:** A `cdylib` (`pv_core.dll`) with a C ABI keeps the Rust and C++ runtimes separate. It was chosen under the earlier mixed MinGW setup and is kept under MSVC.
- **Memory ownership:** Strings allocated by Rust are freed exclusively via `pv_string_free` / `pv_file_probe_free`. `CoreBridge` wraps this with RAII in C++.
- **Call granularity:** Coarse-grained (file probing, path helpers, generation counters); never called per-vertex or per-frame inside the render loop. Mesh parsing passes whole arrays (`pv_mesh_read`).

### OpenGL 3.3 Core via `QQuickFramebufferObject`
- Configured in `scripts/Cpp/main/main.cpp` via `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)` and `QSurfaceFormat` (3.3 Core, 24-bit depth, 8-bit stencil, 4× MSAA).
- All GL calls run inside the Scene Graph render thread (`ViewportFboRenderer`).
- If the 4× MSAA FBO is invalid, `ViewportFboRenderer::createFramebufferObject` falls back to 1× (logged via `qWarning`).
- Node world matrices are resolved by `pv::detail::resolveWorldMatrices` (`SceneData.h`): order-independent (glTF parents may follow children), cycle-safe.
- Normal mapping uses a world-position cotangent frame (`perturbNormal(N, vWorldPos, uv)`); the vertex normal matrix is guarded against singular `uModel`.
- **GPU cleanup:** `closeModel()` resets `m_activeModel` (`std::shared_ptr<pv::SceneModel>`) and increments `m_sceneRevision`. On the next sync/render, `Renderer::releaseScene()` calls `glDeleteBuffers`, `glDeleteVertexArrays`, and `glDeleteTextures` for all uploaded assets.

### Async Load Cancellation
- `openModel()` and `closeModel()` call `pv::CoreBridge::nextGeneration()`.
- When `QtConcurrent::run` completes, results are discarded if `out.generation != pv::CoreBridge::currentGeneration()`.

### Licensing & Blender Research Boundary
- Blender core C/C++ is **GPL-2.0-or-later**; a partial copy is vendored in `third_party/blender/` and is not compiled or linked. Do not link or copy it into PrismView sources.
- `io_scene_gltf2` (Apache-2.0) was consulted only conceptually (Y-up conventions, split normals, PBR metallic-roughness).
- Vendored parsers (`third_party/cgltf.h`, `third_party/stb_image.h`) are unmodified MIT / Public Domain headers.

Authoritative docs: [../docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md), [../docs/THIRD_PARTY_LICENSES.md](../docs/THIRD_PARTY_LICENSES.md).
