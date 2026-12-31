# Conventions, Limitations & Gaps — PrismView

## Repository & Coding Conventions

- Keep `scripts/Rust/` dependency-free (`std` only) unless justified in `.claude/docs/DEPENDENCIES.md`.
- Keep `scripts/Rust/include/pv_core.h`, `scripts/Rust/src/lib.rs`, and `scripts/Cpp/src/CoreBridge.cpp` strictly ABI-synchronized.
- Keep all OpenGL calls on the Scene Graph render thread inside `scripts/Cpp/src/Renderer.cpp` / `ViewportItem.cpp`.
- Never commit `out/`, `scripts/Rust/target/`, `.pytest_cache/`, or generated fixture assets (enforced by `.gitignore`).
- All standalone project docs live in `.claude/docs/`; root holds only the lightweight `CLAUDE.md` memory linker.

## Verified Limitations

- **FBX (`.fbx`):** Supported via vendored `ufbx` (`third_party/ufbx.h`, `third_party/ufbx.c`, `scripts/Cpp/src/FbxLoader.cpp`). Loads meshes (triangulated), hierarchy, PBR/diffuse materials, embedded/relative textures (with traversal protection), precomputed tangents, and baked node keyframe animations (`ufbx_bake_anim`).
- **Skinning & Morphs:** glTF skins are loaded (`SkinData`, `JOINTS_0`/`WEIGHTS_0`) and applied in the vertex shader via a packed `GL_RGBA32F` 2D palette texture (`uJointTex` on `GL_TEXTURE7`, 256 `mat4`s / 1024 texels per row, `texelFetch`, `SceneModel::evaluateSkinJointMatrices`). The old 128-joint uniform array limit is removed (capacity scales up to `GL_MAX_TEXTURE_SIZE * 256` joints total per frame, with vertex `uint16_t` `JOINTS_0` warning only above 65,536 joints). Palettes are evaluated and uploaded once per frame for both the shadow-depth and PBR/wireframe-overlay passes. Skinned meshes use identity model matrix. `KHR_materials_emissive_strength` scales emissive. glTF morph targets (`POSITION`/`NORMAL` deltas + animated `weights` + slider preview) update dynamic `GL_DYNAMIC_DRAW` VBOs on change.
- **Animation interpolation:** glTF `LINEAR`, `STEP` and `CUBICSPLINE` are honoured for translation, rotation, scale and morph weights (`findKeySpan` / `hermite` in `SceneData.h`; regression test `testGltfAnimationInterpolation`). FBX clips are baked and played as linear.
- **Lighting & normals:** Dynamic 3-point lighting rig (Neutral/Rim/Hard Key, exposure EV, azimuth/elevation), 2048×2048 directional depth FBO with 16-tap rotated Vogel disk soft shadows on the key light, soft ground contact/projected shadow plane, and optional equirectangular `.hdr` IBL (`stbi_loadf_from_memory`, `GL_RGBA16F` mip chain, optional skybox). Normal mapping prefers precomputed orthogonalized vertex tangents (`computeMeshTangents` / glTF `TANGENT`) with derivative screen-space TBN fallback. PBR materials also honour glTF/FBX `emissiveTexture` (multiplied with `emissiveFactor` / `KHR_materials_emissive_strength`) and `occlusionTexture` (`occlusionStrength` modulating IBL/ambient terms). PBR and skybox output use a minimal AgX tonemapper (`ShaderCommon.h`). HDR IBL is split-sum (`EnvironmentFilter`: GGX-prefiltered equirect mips, irradiance map, BRDF LUT).
- **Image quality:** 4× MSAA, up to 16× anisotropic filtering, sRGB storage for base-colour/emissive textures (shader decodes textures also read as data), specular anti-aliasing from normal derivatives, and `Accumulator`: 32 jittered samples averaged while nothing changes. Any `item->update()` restarts the set; the first sample is the plain frame. Screenshots render the full set.
- **Viewport performance (Intel UHD, 2.17 M triangle model, 1700×1000 viewport, turntable):** about 40 fps; with 2× MSAA instead of 4× it reached 52 fps but edges were visibly more stair-stepped while moving (4× kept). The shadow map is cached and redrawn only when the light, pose, morphs, visibility or meshes change. The wheel zoom glides (`ViewerController::wheelZoomShare`) and playback follows real elapsed time.
- **Alpha & embedded images:** glTF `alphaMode` is honoured (Opaque ignores base-colour alpha; Mask discards below cutoff; Blend uses it). Base64 data-URI images are decoded with exact padding-aware size and warn on failure. Texture cache is keyed by image + colour space.
- **State persistence:** Recent files (max 10, deduplicated), background preset, grid/axes state, inspector open state, unit system, and active theme persist via `QSettings` (`IniFormat`, `%APPDATA%\PrismView\PrismView.ini`).
- **Packaging:** `scripts/PowerShell/package_windows.ps1` produces a standalone portable bundle in `out/dist/PrismView/` using `windeployqt.exe` + the MSVC runtime DLLs (verified with bare `C:\Windows\system32;C:\Windows` PATH).
- **Dropdown lists must render at overlay level:** an open `StudioComboBox` list is a child of its HUD/Inspector parent, and presses over it did not reach its rows (they fell through to the viewport/scrim below). Fixed by reparenting the open list to `comboOverlay` in `Main.qml` via `ComboState`. Verified in the running app: HUD and Inspector dropdowns select values, close on selection, and close on outside click. Animation dock dropdowns were verified by the user. Do not add a full-size MouseArea below the panels to close lists; use the overlay.
- **Theme guard:** `scripts/Python/generate_theme.py` forbids any QML token matching `^on[A-Z]` across all `scripts/Themes/*.json` presets.
- **Progressive upload:** `Renderer::uploadScene` only creates 1×1 white texture placeholders; `Renderer::uploadPendingResources` then uploads meshes (budget `kMeshUploadBytesPerFrame`) and, once meshes are done, one texture per frame (`kTextureUploadsPerFrame`). Each frame does one kind of work. `ViewportItem` queues `update()` until done.
- **Telemetry:** Set `PV_TELEMETRY=1` (with `QT_FORCE_STDERR_LOGGING=1` on Windows) to log scene upload stats, per-texture chunk times and frame times from `ViewportItem.cpp`. Headless/automated viewport screenshots can also be captured via `--screenshot <png>` (with optional `--anim-time`, `--camera-preset`, `--lighting-preset`, `--light-azimuth`, `--hdr`, `--settle-ms`).
- **Visual QA & Validation:** Visually verified across real Khronos glTF sample models (`DamagedHelmet.glb`, `NormalTangentMirrorTest.glb`, `CesiumMan.glb`, `AnimatedMorphCube.glb`), a real ShapeMini export (`Claude Starburst Face-20261217-190343.glb`, 774,744 tris), and synthetic QA assets (`shadow_anim_test.glb`, `large_progressive_test.glb` 92.2 MB CPU / 518,400 tris / 4×2048² textures, `studio_env.hdr`):
  - **Progressive upload (`PV_TELEMETRY=1`):** `large_progressive_test.glb` created placeholders in `0.42 ms`, streamed 8 meshes across 4 frames (`1.82–3.08 ms`/chunk, 2 meshes/frame), streamed 4×2048² textures 1/frame (`5.84–18.43 ms`/chunk), and ran steady-state frames in `0.10–0.34 ms` with zero multi-second stalls. `DamagedHelmet.glb` (85.1 MB CPU, 5×2048² textures) streamed in `0.58 ms` initial + `0.59 ms` mesh + `10.64–19.71 ms`/texture, steady-state `0.08–0.23 ms`.
  - **Animation, shadows & normals:** Verified skeletal skinning (`CesiumMan.glb` across `0.0s`/`0.5s`/`1.0s`), morph target deformation (`AnimatedMorphCube.glb` across `0.0s`/`1.0s`/`2.0s`), rotating node + 2048×2048 PCF shadow sweep (`shadow_anim_test.glb`), tangent handedness across mirrored UVs (`NormalTangentMirrorTest.glb` Geometry/Normal/V-Mirror/U-Mirror columns), and PBR + HDR IBL reflections (`DamagedHelmet.glb`).
  - **QA fixes applied:** Added `emissiveTexture` and `occlusionTexture` support (`SceneData.h`, `ModelLoader.cpp`, `FbxLoader.cpp`, `Renderer.cpp`); updated `SceneModel::recomputeStatsAndBounds()` to evaluate initial-pose skin joint palettes for accurate skinned framing and shadows; increased key-light shadow occlusion factor from `0.82` to `0.94`; fixed `StudioComboBox.qml` `arrowCanvas.requestPaint()` TypeError, `OrientationGizmo.qml` quoted `"Segoe UI"` Canvas font warning, and `Main.qml` left-edge HUD pill clipping via clipped `Flickable`.
  - **Earlier note:** `Betta splendens.glb` uses `KHR_draco_mesh_compression` which is not decoded by `cgltf` alone.

## Untrusted Input Rules (audit 2026-12-30)

- glTF: files are read through a UTF-8 callback (not cgltf's `fopen`), URIs are percent-decoded, external buffers and textures must stay inside the model folder, and `cgltf_validate` runs before any accessor is read.
- `ModelLoader::loadFromFile` and `MeshConverter::convert` catch exceptions: both run on worker threads. The converter rejects face indices past the last vertex.
- Converter meshes use glTF UVs (v = 0 at the top); OBJ and PLY readers and writers flip v. A Blender export times out after 10 minutes and is cancelled when the app quits.
- glTF sizes are checked without overflow (`gltfSizesAreSane`) before `cgltf_validate`, which wraps on huge counts. Sparse accessors are expanded by `AccessorReader` (cgltf's element readers skip them); sparse triangle indices and required Draco/meshopt compression are reported as unsupported.
- Non-finite positions are left out of bounds; the converter rejects them, and writes through `<output>.part` then renames.
- OBJ/MTL: options before a texture file name (`-bm`, `-s`, `-o`, ...) are skipped and `map_kd`/`map_bump` match in any case; a face corner without `vn` gets that triangle's normal.
- `--screenshot` exits with code 1 when the model load or the PNG write fails.
- The camera has no fixed distance cap: fit, zoom limit and clip planes scale with the model (millimetre-sized STL/OBJ).
- QML passes file and folder URLs to C++ unchanged; `stripFileUrl` is for display only.
- **Open:** the converter overwrites an existing output file (default: next to the input) without asking.
- **Open:** `.hdr` loading and filtering run on the UI thread; a `.blend` conversion has no cancel button; the bundle carries `third_party` licences but no Qt (LGPL) notice; the repository has no `LICENSE`.

## Git & Documentation Notes

- Git remote `origin` (`https://github.com/guptaji0358/PrismView.git`) is configured. GitHub Actions CI (`windows-build-and-test`) failed on `master` at `f9c98d6` (CMake looked for the MSVC import library in a GNU build). `ci.yml` now builds with MSVC; not yet verified by a run.
- Pre-existing `.claude/CLAUDE.md` (empty) and `.claude/Skills/` are untracked.
- Root `CLAUDE.md` is the memory linker created by the `project-memory` skill.

Authoritative docs: [../docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md), [../docs/DEPENDENCIES.md](../docs/DEPENDENCIES.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
