# Conventions, Limitations & Gaps — PrismView

## Repository & Coding Conventions

- Keep `core/` dependency-free (`std` only) unless justified in `.claude/docs/DEPENDENCIES.md`.
- Keep `core/include/pv_core.h`, `core/src/lib.rs`, and `engine/src/CoreBridge.cpp` strictly ABI-synchronized.
- Keep all OpenGL calls on the Scene Graph render thread inside `engine/src/Renderer.cpp` / `ViewportItem.cpp`.
- Never commit `build/`, `core/target/`, `.pytest_cache/`, or generated fixture assets (enforced by `.gitignore`).
- All standalone project docs live in `.claude/docs/`; root holds only the lightweight `CLAUDE.md` memory linker.

## Verified Limitations (v0.1.0)

- **FBX (`.fbx`):** Detected by `pv_core` and returns `PV_STATUS_PLANNED_FORMAT` with an honest message; importer (`ufbx`) is not yet integrated.
- **Animation:** Supports glTF node TRS keyframe animations only. GPU skeletal skinning (`JOINTS_0`/`WEIGHTS_0`) and morph targets are not implemented.
- **Lighting & normals:** Uses 3-point directional studio lights + hemisphere ambient (no shadow mapping or HDR IBL yet). Normal mapping uses derivative screen-space TBN instead of precomputed MikkTSpace tangents.
- **State persistence:** Recent files are in-memory only (max 10, deduplicated per session).
- **Packaging:** No `windeployqt.exe` bundle or installer yet; running outside `run.bat` requires Qt/MinGW on `PATH`.
- **Single-file GLB/glTF validation:** Tested with procedural generated fixtures (`animated_cube.glb`, `triangle.stl`, temp OBJ/MTL/STL); large real-world assets and complex multi-texture glTF scenes have not yet been benchmarked or visually verified.

## Git & Documentation Notes

- No Git remote is configured; `master` is currently local-only.
- Pre-existing `.claude/CLAUDE.md` (empty) and `.claude/Skills/` are untracked.
- Root `CLAUDE.md` is the memory linker created by the `project-memory` skill.

Authoritative docs: [../docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md), [../docs/DEPENDENCIES.md](../docs/DEPENDENCIES.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
- **Alpha & embedded images:** glTF `alphaMode` is honoured (Opaque ignores base-colour alpha; Mask discards below cutoff; Blend uses it). Base64 data-URI images are decoded with exact size (padding-aware) and warn on failure. Texture cache is keyed by image + colour space. Regression tests in `tests/test_engine.cpp` (`testGltfAlphaModeAndImageCache`). Visual check on the user's chibi robot model is still pending.
- **Skinning:** glTF skins are loaded (`SkinData`, `JOINTS_0`/`WEIGHTS_0`) and applied in the vertex shader via a per-mesh palette (`uJoints[256]`, `SceneModel::evaluateSkinJointMatrices`). Skinned meshes use identity model matrix. `KHR_materials_emissive_strength` scales emissive. Max 256 joints per skin. Test: `testGltfSkinAndEmissiveStrength`.
