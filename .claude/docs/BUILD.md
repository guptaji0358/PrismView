# Build Instructions — PrismView

## Verified Toolchain (Windows x64)

| Tool | Verified Location / Version |
|---|---|
| Rust / Cargo | rustup `stable-x86_64-pc-windows-msvc` |
| Qt 6 | `E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64` (removable drive; override with `PV_QT_DIR`) |
| C/C++ Compiler | MSVC `cl.exe` from Visual Studio 2026 (toolset 14.52) |
| CMake | Visual Studio bundled CMake |
| Ninja | Visual Studio bundled Ninja |
| Python | Python 3.13.15 (`pytest` 9.1.1) |

Check your environment:

```powershell
.\scripts\PowerShell\check_env.ps1
```

## Automated Build (Recommended)

```powershell
# Release build (Rust core + C++/Qt6 app + C++ tests)
.\scripts\PowerShell\build.ps1

# Build and run Rust, C++, and Python smoke tests
.\scripts\PowerShell\build.ps1 -RunTests

# Debug build
.\scripts\PowerShell\build.ps1 -Config Debug
```

Output binaries:
- `out\build\bin\PrismView.exe`
- `out\build\bin\pv_core.dll` (copied automatically next to executable)
- `out\build\bin\pv_tests.exe`

## Running

If Qt is not on your global `PATH`, run from PowerShell with:

```powershell
$env:PATH = "E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64\bin;$env:PATH"
.\out\build\bin\PrismView.exe
```

You can also pass a model path directly:

```powershell
.\out\build\bin\PrismView.exe path\to\model.glb
```

## Toolchain note
`scripts\PowerShell\toolchain.ps1` sets up the Visual Studio dev shell, Qt and the MSVC Rust toolchain for the build, check and package scripts. The MSYS2 `cargo` on `PATH` is not used. MinGW Qt was removed on 2026-12-29 and is not supported.
