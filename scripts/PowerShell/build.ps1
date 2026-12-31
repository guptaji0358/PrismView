param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [switch]$SkipRust,
    [switch]$RunTests
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

. (Join-Path $PSScriptRoot "toolchain.ps1")
Enter-PvToolchain
$BuildDir = Join-Path $Root "out\build"

Write-Host "=== [0/4] Generating theme tokens (Python -> C + QML) ===" -ForegroundColor Cyan
python (Join-Path $Root "scripts\Python\generate_theme.py")
if ($LASTEXITCODE -ne 0) { throw "Theme token generation failed" }

if (-not $SkipRust) {
    Write-Host "=== [1/4] Building Rust core (pv_core) ===" -ForegroundColor Cyan
    Push-Location (Join-Path $Root "scripts\Rust")
    try {
        & $Cargo build --release --target $RustTarget
        if ($LASTEXITCODE -ne 0) { throw "Cargo build failed" }
    } finally {
        Pop-Location
    }
}

Write-Host "=== [2/4] Configuring CMake + Qt (MSVC) ===" -ForegroundColor Cyan
& $CMakeExe -S $Root -B $BuildDir -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Config" `
    "-DCMAKE_PREFIX_PATH=$QtDir" `
    "-DCMAKE_MAKE_PROGRAM=$NinjaExe" `
    "-DCMAKE_C_COMPILER=cl.exe" `
    "-DCMAKE_CXX_COMPILER=cl.exe"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

Write-Host "=== [3/4] Building PrismView + Tests ===" -ForegroundColor Cyan
& $CMakeExe --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed" }

if ($RunTests) {
    Write-Host "=== [4/4] Running Automated Tests ===" -ForegroundColor Cyan
    Push-Location (Join-Path $Root "scripts\Rust")
    try {
        & $Cargo test --target $RustTarget
        if ($LASTEXITCODE -ne 0) { throw "Rust tests failed" }
    } finally {
        Pop-Location
    }

    & (Join-Path $Root "out\build\bin\pv_tests.exe")
    if ($LASTEXITCODE -ne 0) { throw "C++ tests failed" }

    & (Join-Path $Root "out\build\bin\pv_converter_tests.exe")
    if ($LASTEXITCODE -ne 0) { throw "Converter tests failed" }

    python -m pytest (Join-Path $Root "scripts\Tests\python") -v
    if ($LASTEXITCODE -ne 0) { throw "Python smoke tests failed" }
}

Write-Host "=== Build Complete: $BuildDir\bin\PrismView.exe ===" -ForegroundColor Green
