# Conventions, Limitations & Gaps — PrismView

## Repository & Coding Conventions

- Keep `core/` dependency-free (`std` only) unless justified in `.claude/docs/DEPENDENCIES.md`.
- Keep `core/include/pv_core.h`, `core/src/lib.rs`, and `engine/src/CoreBridge.cpp` strictly ABI-synchronized.
- Keep all OpenGL calls on the Scene Graph render thread inside `engine/src/Renderer.cpp` / `ViewportItem.cpp`.
- Never commit `build/`, `core/target/`, `.pytest_cache/`, or generated fixture assets (enforced by `.gitignore`).
- All standalone project docs live in `.claude/docs/`; root holds only the lightweight `CLAUDE.md` memory linker.

## Verified Limitations

- **FBX (`.fbx`):** Detected by `pv_core` and returns `PV_STATUS_PLANNED_FORMAT`. `engine/include/FbxLoader.h` provides the honest loader stub; downloading `ufbx.h`/`ufbx.c` from `raw.githubusercontent.com` timed out in this offline environment.
- **Skinning & Morphs:** glTF skins are loaded (`SkinData`, `JOINTS_0`/`WEIGHTS_0`) and applied in the vertex shader (`uJoints[64]`, `kMaxSkinJoints = 64` in `SceneData.h`, `SceneModel::evaluateSkinJointMatrices`). Skinned meshes use identity model matrix. `KHR_materials_emissive_strength` scales emissive. glTF morph targets (`POSITION`/`NORMAL` deltas + animated `weights` + slider preview) update dynamic `GL_DYNAMIC_DRAW` VBOs on change.
- **Lighting & normals:** Dynamic 3-point lighting rig (Neutral/Rim/Hard Key, exposure EV, azimuth/elevation), soft ground contact/projected shadow plane, and optional equirectangular `.hdr` IBL (`stbi_loadf_from_memory`, `GL_RGBA16F` mip chain, optional skybox). Normal mapping uses derivative screen-space TBN instead of precomputed MikkTSpace tangents.
- **Alpha & embedded images:** glTF `alphaMode` is honoured (Opaque ignores base-colour alpha; Mask discards below cutoff; Blend uses it). Base64 data-URI images are decoded with exact padding-aware size and warn on failure. Texture cache is keyed by image + colour space.
- **State persistence:** Recent files (max 10, deduplicated), background preset, grid/axes state, inspector open state, unit system, and active theme persist via `QSettings` (`IniFormat`, `%APPDATA%\PrismView\PrismView.ini`).
- **Packaging:** `scripts/package_windows.ps1` produces a standalone portable bundle in `dist/PrismView/` using `windeployqt.exe` + MinGW runtime DLLs (verified with bare `C:\Windows\system32;C:\Windows` PATH).
- **Theme guard:** `scripts/generate_theme.py` forbids any QML token matching `^on[A-Z]` across all `app/themes/*.json` presets.
- **Validation note:** Large real-world multi-texture glTF/HDR assets have not yet been visually inspected or benchmarked in this automated pass; unit/smoke tests cover synthetic fixtures.

## Git & Documentation Notes

- No Git remote is configured; `master` is currently local-only.
- Pre-existing `.claude/CLAUDE.md` (empty) and `.claude/Skills/` are untracked.
- Root `CLAUDE.md` is the memory linker created by the `project-memory` skill.

Authoritative docs: [../docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md), [../docs/DEPENDENCIES.md](../docs/DEPENDENCIES.md), [../docs/ROADMAP.md](../docs/ROADMAP.md).
