# Conventions, Limitations & Gaps — PrismView

## Repository & Coding Conventions

- Keep `core/` dependency-free (`std` only) unless justified in `.claude/docs/DEPENDENCIES.md`.
- Keep `core/include/pv_core.h`, `core/src/lib.rs`, and `engine/src/CoreBridge.cpp` strictly ABI-synchronized.
- Keep all OpenGL calls on the Scene Graph render thread inside `engine/src/Renderer.cpp` / `ViewportItem.cpp`.
- Never commit `build/`, `core/target/`, `.pytest_cache/`, or generated fixture assets (enforced by `.gitignore`).
- All standalone project docs live in `.claude/docs/`; root holds only the lightweight `CLAUDE.md` memory linker.

## Verified Limitations

- **FBX (`.fbx`):** Supported via vendored `ufbx` (`third_party/ufbx.h`, `third_party/ufbx.c`, `engine/src/FbxLoader.cpp`). Loads meshes (triangulated), hierarchy, PBR/diffuse materials, embedded/relative textures (with traversal protection), precomputed tangents, and baked node keyframe animations (`ufbx_bake_anim`).
- **Skinning & Morphs:** glTF skins are loaded (`SkinData`, `JOINTS_0`/`WEIGHTS_0`) and applied in the vertex shader (`uJoints[128]`, `kMaxSkinJoints = 128` in `SceneData.h`, `SceneModel::evaluateSkinJointMatrices`). Skins exceeding 128 joints emit a load warning. Skinned meshes use identity model matrix. `KHR_materials_emissive_strength` scales emissive. glTF morph targets (`POSITION`/`NORMAL` deltas + animated `weights` + slider preview) update dynamic `GL_DYNAMIC_DRAW` VBOs on change.
- **Lighting & normals:** Dynamic 3-point lighting rig (Neutral/Rim/Hard Key, exposure EV, azimuth/elevation), 2048×2048 directional depth FBO with 3×3 PCF soft shadows on the key light, soft ground contact/projected shadow plane, and optional equirectangular `.hdr` IBL (`stbi_loadf_from_memory`, `GL_RGBA16F` mip chain, optional skybox). Normal mapping prefers precomputed orthogonalized vertex tangents (`computeMeshTangents` / glTF `TANGENT`) with derivative screen-space TBN fallback.
- **Alpha & embedded images:** glTF `alphaMode` is honoured (Opaque ignores base-colour alpha; Mask discards below cutoff; Blend uses it). Base64 data-URI images are decoded with exact padding-aware size and warn on failure. Texture cache is keyed by image + colour space.
- **State persistence:** Recent files (max 10, deduplicated), background preset, grid/axes state, inspector open state, unit system, and active theme persist via `QSettings` (`IniFormat`, `%APPDATA%\PrismView\PrismView.ini`).
- **Packaging:** `scripts/package_windows.ps1` produces a standalone portable bundle in `dist/PrismView/` using `windeployqt.exe` + MinGW runtime DLLs (verified with bare `C:\Windows\system32;C:\Windows` PATH).
- **Theme guard:** `scripts/generate_theme.py` forbids any QML token matching `^on[A-Z]` across all `app/themes/*.json` presets.
- **Progressive upload:** `Renderer::uploadScene` only creates 1×1 white texture placeholders; `Renderer::uploadPendingResources` then uploads meshes (budget `kMeshUploadBytesPerFrame`) and, once meshes are done, one texture per frame (`kTextureUploadsPerFrame`). Each frame does one kind of work. `ViewportItem` queues `update()` until done.
- **Telemetry:** Set `PV_TELEMETRY=1` (with `QT_FORCE_STDERR_LOGGING=1` on Windows) to log scene upload stats, per-texture chunk times and frame times from `ViewportItem.cpp`.
- **Validation note:** Measured on three user GLBs (`bot.glb` 116.7 MB, 3×4096² textures: largest stall 70 ms; `Betta splendens.glb`, `cirrhilabrus finifenmaa.glb`: chunks under 6 ms). The Betta file's meshes use `KHR_draco_mesh_compression` and are not decoded, so they do not draw. Animation playback and shadow/normal quality have not been visually verified.

## Git & Documentation Notes

- No Git remote is configured; `master` is currently local-only.
- Pre-existing `.claude/CLAUDE.md` (empty) and `.claude/Skills/` are untracked.
- Root `CLAUDE.md` is the memory linker created by the `project-memory` skill.

Authoritative docs: [../docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md), [../docs/DEPENDENCIES.md](../docs/DEPENDENCIES.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
