# Build, Run & Test — PrismView

## Verified Windows Toolchain

| Tool | Verified Path / Version |
|---|---|
| Rust / Cargo | rustup `stable-x86_64-pc-windows-msvc` |
| Qt 6 | `E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64` (removable drive; override with `PV_QT_DIR`) |
| C/C++ Compiler | MSVC `cl.exe` from Visual Studio 2026 (toolset 14.52) |
| CMake | Visual Studio bundled CMake |
| Ninja | Visual Studio bundled Ninja |
| Python / pytest | Python 3.13.15 / pytest 9.1.1 |
| GPU (dev host) | Intel(R) UHD Graphics (driver `32.0.101.7076`) |

`scripts\PowerShell\toolchain.ps1` sets up the Visual Studio dev shell, Qt and the MSVC Rust toolchain for the build, check and package scripts. The MSYS2 `cargo` on `PATH` is not used. MinGW Qt was removed on 2026-12-29 and is not supported.

## Build & Run Commands

```powershell
# Check installed tools
.\scripts\PowerShell\check_env.ps1

# Full Release build (Rust core + C++/Qt6 app + C++ tests)
.\scripts\PowerShell\build.ps1

# Full build + Rust, C++, and Python smoke tests
.\scripts\PowerShell\build.ps1 -RunTests

# Rebuild C++/Qt6 only (skip Cargo) + run tests
.\scripts\PowerShell\build.ps1 -SkipRust -RunTests

# Rebuild + auto-launch GUI (forwards optional CLI args)
.\run.bat [path\to\model.glb]
```

## Runtime Outputs

- `out\build\bin\PrismView.exe` — main desktop executable.
- `out\build\bin\pv_core.dll` — copied post-build from `scripts\Rust\target\x86_64-pc-windows-msvc\release\`.
- `out\build\bin\pv_tests.exe` — C++ test binary.

If launching `PrismView.exe` directly without `run.bat`, prepend `E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64\bin` to `PATH`.

## Verified Test Baseline (v0.1.0)

Last verified full run (`scripts/PowerShell/build.ps1 -RunTests`, which includes `pv_converter_tests.exe`, 2026-12-30, MSVC + Qt 6.12.1):
- **Rust (`cargo test` in `scripts/Rust/`):** 13 passed, 0 failed (upper-case and long-named ASCII STL, network-share paths, format probing, GLB/STL headers, FBX status, generation tokens, recent files ring, relative-path guard).
- **C++ (`pv_tests.exe`):** `ALL C++ TESTS PASSED.` (bridge, camera/ortho, repeated cube cleanup, OBJ/MTL quad triangulation + missing texture warning, ASCII STL, invalid/empty/missing/FBX files, animated GLB matrix eval, out-of-order glTF parent/child world matrices and cycle guard).
- **Python (`pytest scripts/Tests/python -v`):** 4 passed (artifacts, `pv_tests.exe` with generated `animated_cube.glb`, `PrismView.exe --smoke-quit-ms 1200 animated_cube.glb` exit 0, `--screenshot` of an unloadable model exits 1).

## Build Quirks to Remember

- The first launch of a freshly built `PrismView.exe` can take about 20 s and time out the smoke test; run `pytest scripts/Tests/python` again.
- In PowerShell scripts passing `-D` flags to CMake, quote `"-DCMAKE_BUILD_TYPE=$Config"` so PowerShell expands `$Config` instead of passing a literal string to Ninja rules.
- `CMAKE_PREFIX_PATH` may emit a benign `Could NOT find WrapVulkanHeaders` message; Vulkan is not used.

Authoritative docs: [../docs/BUILD.md](../docs/BUILD.md), [../docs/TESTING.md](../docs/TESTING.md).
