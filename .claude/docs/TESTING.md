# Testing — PrismView

## Test Layers

1. **Rust Core Unit Tests** (`cargo test` in `scripts/Rust/`)
   - File size formatting.
   - Missing file, empty file, valid binary STL, truncated binary STL, valid GLB header.
   - FBX planned-format detection.
   - Monotonic generation counter.
   - Recent files deduplication and cap.

2. **C++ Engine Integration Tests** (`out/build/bin/pv_tests.exe`)
   - Rust C ABI bridge round-trip (`CoreBridge`).
   - Camera orbit, zoom, bounds fit, orthographic projection matrix.
   - Repeated procedural cube creation and cleanup cycles.
   - Wavefront OBJ + MTL loading with quad fan-triangulation and missing texture warning handling.
   - ASCII STL loading, invalid/empty/missing files, FBX honest error reporting.
   - Animated GLB loading and node matrix evaluation across time.

3. **Python End-to-End Smoke Suite** (`python -m pytest scripts/Tests/python -v`)
   - Generates lightweight temporary `.glb` (with `TurntableSpin` animation) and `.stl` fixtures in `tmp_path`.
   - Verifies build output artifacts (`PrismView.exe`, `pv_core.dll`, `pv_tests.exe`).
   - Runs `pv_tests.exe` with the generated animated GLB.
   - Launches `PrismView.exe --smoke-quit-ms 1200 <animated_cube.glb>` to confirm native startup, OpenGL viewport initialization, async model load, and clean shutdown.

## Running All Tests

```powershell
.\scripts\PowerShell\build.ps1 -RunTests
```
